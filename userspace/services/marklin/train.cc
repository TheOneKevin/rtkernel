#include "train.h"

#include <user/rpc.h>
#include <user/services.h>

#include <cassert>
#include <experimental/coroutine>
#include <optional>
#include <stdexcept>

#include "corolib.h"
#include "marklin.h"
#include "rpc_wrapper/marklin.h"
#include "track_graph.h"

using NormPos = TrackGraph::NormPos;
using TrackIt = TrackGraph::iterator;
using Segment = TrackGraph::Segment;
using SequenceCommand = rpc_wrapper::marklin::_::SequenceCommand;
using CoFunc = rpc_wrapper::marklin::_::SequenceCommand::CoFunc;
using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;
using Sequencer = rpc_wrapper::marklin::_::Sequencer;
using rpc_wrapper::marklin::NodeId;
using rpc_wrapper::marklin::_::TrainControl;

//===----------------------------------------------------------------------===//
// Train public API functions
//===----------------------------------------------------------------------===//

Train::Train(uint8_t id, FILE* marklin, tid_t sequencer)
      : id_{id},
        marklin_{marklin},
        sequencer_{sequencer},
        is_sequencer_deferred_{false},
        k_state_{},
        cur_state_{},
        tasks_{},
        cur_segment_{},
        next_req_state_{std::nullopt},
        user_seq_{} {
   set_train_speed(0);
}

void Train::set_train_speed(unsigned speed) {
   // Check arguments
   if (speed > 14 || speed < 0) {
      throw std::invalid_argument{"speed level must be within [0, 14]"};
   }
   // Send the train speed command
   std::putc(speed & 0xFF, marklin_);
   std::putc(id_, marklin_);
   std::fflush(marklin_);
   // If the train was stationary, update the initial measurement
   if (cur_state_.speed_level == 0 && speed > 0) {
      k_state_.last_sensor_time = user::services::time();
   }
   // Update the current speed
   cur_state_.speed_level = speed;
}

EventAwaitable Train::upload(Sequencer& seq) {
   static SerializedSequenceT buf{};
   if (!seq.validate()) {
      throw std::runtime_error{"Tried to upload invalid sequence :("};
   }
   if (!is_sequencer_deferred_) {
      throw std::runtime_error{"Called upload() when sequencer is not deferred"};
   }
   buf.resize(0);
   seq.serialize(id_, buf);
   seq.reset();
   is_sequencer_deferred_ = false;
   user::rpc::defer_reply<seq::CoroNotify>(sequencer_.get_tid(), buf);
   return tasks_.await(TrainEvent::CORO_COMMAND);
}

void Train::dump() const {
   user::log("id=%d sl=%d avg_v=%fmm/tick est_t=%lldus err=%lldus @ %s\r\n", //
             (int)id_, cur_state_.speed_level, k_state_.average_last_velocity,
             k_state_.estimated_next_arrival, k_state_.last_arrival_time_error,
             k_state_.last_sensor.name());
}

Segment Train::cur_segment() const { return cur_segment_; }

std::optional<Segment> Train::next_segment(mm_t dX) const {
   auto [seg_st, seg_fn] = cur_segment();
   auto next_seg_st = seg_fn;
   auto next_seg_fn = seg_fn;
   // If the start of this segment is the terminal, then we're done
   if (next_seg_st == cur_state_.terminal) {
      return std::nullopt;
   }
   if (dX < mm_t{10}) {
      dX = mm_t{10};
   }
   while (next_seg_st.distance_to(next_seg_fn) < dX) {
      ++next_seg_fn;
      if (next_seg_fn == cur_state_.terminal) break;
      if (!next_seg_fn) return std::nullopt;
   }
   return Segment{next_seg_st, next_seg_fn};
}

//===----------------------------------------------------------------------===//
// Train event handlers
//===----------------------------------------------------------------------===//

void Train::on_next_sensor_hit(tick_t when) {
   using mm_per_tick = double;
   if (!k_state_.last_sensor) return;
   // Do speed calculations here. We have to be careful with the iterator ++
   // operator as it will modify the iterator.
   auto it = k_state_.last_sensor;
   const auto last_sensor = it;
   const auto cur_sensor = ++it;
   const auto next_sensor = ++it;
   const mm_t deltaX = last_sensor.distance_to(cur_sensor);
   // Then, the velocity is in mm/tick
   const tick_t deltaT = std::max(when - k_state_.last_sensor_time, 1_ticks);
   const mm_per_tick last_velocity = double(deltaX) / double(deltaT);
   // And we can estimate the next arrival time
   const tick_t arrival_error = when - k_state_.estimated_next_arrival;
   tick_t next_arrival = 0_ticks;
   if (next_sensor) {
      const auto next_deltaX = cur_sensor.distance_to(next_sensor);
      const auto next_deltaT = double(next_deltaX) / last_velocity;
      const auto next_deltaT_abs = tick_t{uint64_t(std::abs(next_deltaT))};
      next_arrival = when + next_deltaT_abs;
   }
   // Update the current state
   ++k_state_.last_sensor;
   k_state_.average_last_velocity = last_velocity;
   k_state_.last_sensor_time = when;
   k_state_.last_arrival_time_error = arrival_error;
   k_state_.estimated_next_arrival = next_arrival;
   if (is_log_enabled(LogType::TrainKinematics)) {
      user::log("dX = %lldmm dT = %lldticks\r\n", int64_t(deltaX), int64_t{deltaT});
      dump();
   }
}

void Train::on_coro_command(SequenceCommand::Op op, CoFunc fn_id) {
   // Resume all coroutines waiting on us
   is_sequencer_deferred_ = true;
   tasks_.notify(TrainEvent::CORO_COMMAND);
   switch (op) {
      case SequenceCommand::Op::CO_CALL: {
         TrainTask task;
         switch (fn_id) {
            case CoFunc::MoveOneSegment:
               task = coro_move_one_segment();
               break;
            case CoFunc::WaitForSequence:
               task = coro_wait_for_sequence();
               break;
            default: // Unknown function, just ignore it
               return;
         }
         tasks_.add(task);
         break;
      }
      case SequenceCommand::Op::CO_RESUME: {
         break;
      }
      default: // Not a coroutine op, just ignore it
         return;
   }
}

void Train::on_user_new_sequence(tid_t caller, SerializedSequenceT buf, bool blocking) {
   if (user_seq_.present) {
      user::log("Warning: Train %d has a pending user sequence that will be replaced.\r\n",
                (int)id_);
   }
   user_seq_.present = true;
   user_seq_.blocking = blocking;
   user_seq_.caller = caller;
   user_seq_.seq.deserialize(buf);
   tasks_.add(coro_run_user_sequence());
   tasks_.notify(TrainEvent::USER_NEW_SEQUENCE);
}

void Train::on_user_train_control(TrainControl ctl) {
   RouteInfo ri{};
   auto& track = TrackGraph::inst();
   if (next_req_state_) ri = next_req_state_.value();
   if (ctl.cmd.set_speed_level) {
      ri.speed_level = ctl.new_speed_level;
   }
   if (ctl.cmd.set_destination) {
      auto [ sensor, offset_mm ] = ctl.new_destination;
      auto dest_it = track.get_sensor(sensor);
      // Using the end of current segment as srce since it's garanteed that the train
      // will reach there. We should not change anything within current segment.
      auto route_it = track.dijkstra(cur_segment_.second, dest_it);
      ri.cur_route = route_it;
      // TODO: How to deal with the offset? (allow pass or not pass a switch node?)
      if (offset_mm > 0) {
         ri.terminal = ++dest_it;
      } else {
         ri.terminal = dest_it;
      }
   }
   next_req_state_ = ri;
}

int Train::on_location_changed(NodeId node) {
   int id = node.num_id;
   char name[3]{node.str_id[0], node.str_id[1], 0};
   user::log("Request locate train %d at %s%d\r\n", (int)id_, name, id);

   TrackIt it;
   if (name[0] == 'E' && name[1] == 'N') {
      it = TrackGraph::inst().get_boundary(id, false);
   } else if (name[0] >= 'A' && name[0] <= 'E') {
      SensorId sensor_id{.bank = name[0], .index = (unsigned char)id};
      it = TrackGraph::inst().get_sensor(sensor_id);
   } else {
      user::log("Warning: Unknown location node\r\n");
      return -1;
   }

   // Forcibly reset the train's route and position tracking
   k_state_.last_sensor = it;
   cur_state_.cur_route = it;
   cur_segment_ = TrackGraph::Segment{it, it};
   auto next_seg = next_segment(mm_t{200});
   ensure_value(next_seg, "Train cannot be located at the this segment");
   cur_segment_ = next_seg.value();

   bool valid = TrackGraph::inst().push_segment(id_, cur_segment_);
   if (!valid) {
      throw std::runtime_error{"Locate failed: Start segment is occupied!"};
   }
   return 0;
}

void Train::on_switch_mode_change() {
   // Clear the route of the train
   next_req_state_ = RouteInfo{.speed_level = -1, .cur_route = k_state_.last_sensor};
}

//===----------------------------------------------------------------------===//
// Train kinematic modelling
//===----------------------------------------------------------------------===//

mm_t Train::compute_stop_distance(double v0) const {
   // TODO(kevin): Adjust this alpha value here
   const double alpha = 0.03;
   const double dX = v0 * v0 * alpha;
   if (dX == 0.0) {
      return mm_t{int64_t(0.5 * 5 * 5)};
   } else {
      return mm_t{int64_t(dX)};
   }
}

std::optional<NormPos> Train::compute_stop_point(Segment segment, double v0) const {
   const auto [ seg_st, seg_fn ] = segment;
   const mm_t dX = compute_stop_distance(v0);
   mm_t dist = seg_st.distance_to(seg_fn);

   // Stop distance is greater than the segment distance
   if (dist < dX) {
      return std::nullopt;
   }

   // The segment is already the last one, we don't need to iterate down
   if (seg_fn.is_exit()) {
      return seg_st.to_norm_pos(dist - dX);
   }

   TrackIt it = seg_st;
   dist = dist - dX;

   while (true) {
      TrackIt curr_it = it;
      TrackIt next_it = ++it;
      mm_t curr_dist = curr_it.distance_to(next_it);
      mm_t new_dist = dist - curr_dist;

      if (new_dist < 0) {
         return curr_it.to_norm_pos(dist);
      } else if (new_dist == 0) {
         if (next_it.is_exit()) {
            return curr_it.to_norm_pos(dist);
         } else {
            return next_it.to_norm_pos(new_dist);
         }
      }

      dist = dist - curr_dist;
   }
}

Train::TemporalPos Train::compute_seq_pos(NormPos p, double v0) const {
   const double dX = (double)int64_t(p.offset());
   const double dt = v0 == 0 ? 0.0 : std::abs(dX / v0);
   const tick_t dt_int = tick_t{uint64_t(std::round(dt))};
   auto sensor = p.it().to_sensor();
   return TemporalPos{
         .sensor = sensor,
         .delay = dt_int,
   };
}
