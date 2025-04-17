#include "train.h"

#include <user/rpc.h>
#include <user/services.h>

#include <cassert>
#include <cstdio>
#include <experimental/coroutine>
#include <optional>
#include <stdexcept>

#include "core/constants.h"
#include "corolib.h"
#include "marklin.h"
#include "measure_data.inc"
#include "rpc_wrapper/marklin.h"
#include "track_graph.h"
#include "user/print.h"

using TrackIt = TrackGraph::iterator;
using NormPos = TrackGraph::NormPos;
using Segment = TrackGraph::Segment;
using RouteSt = TrackGraph::RouteStart;
using SequenceCommand = rpc_wrapper::marklin::_::SequenceCommand;
using CoFunc = rpc_wrapper::marklin::_::SequenceCommand::CoFunc;
using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;
using Sequencer = rpc_wrapper::marklin::_::Sequencer;
using NodeId = rpc_wrapper::marklin::NodeId;
using TrainControl = rpc_wrapper::marklin::_::TrainControl;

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
        user_seq_{} {
   set_train_speed(0);
}

void Train::set_train_speed(unsigned speed) {
   // Check arguments
   if (speed > 14 || speed < 0) {
      throw std::invalid_argument{"speed level must be within [0, 14]"};
   }
   // Send the train speed command
   std::putc((speed + 16), marklin_);
   std::putc(id_, marklin_);
   std::fflush(marklin_);
   // If the train was stationary, update the initial measurement
   if (k_state_.speed_level == 0 && speed > 0) {
      k_state_.last_sensor_time = user::services::time();
   }
   // Update the current speed
   k_state_.speed_level = speed;
}

void Train::dump() const {
   user::log("[Train %d] sl=%d avg_v=%fmm/tick est_t=%lldus err=%lldus @ %s, Xstop=%ld\r\n", //
             (int)id_, k_state_.speed_level, k_state_.average_last_velocity,
             k_state_.estimated_next_arrival, k_state_.last_arrival_time_error,
             k_state_.last_sensor.name(), k_state_.last_stop_dist_estimate);
}

//===----------------------------------------------------------------------===//
// Train event handlers
//===----------------------------------------------------------------------===//

void Train::on_next_sensor_hit(tick_t when, uint8_t payload) {
   // Only update the state but not the segment info
   if (payload == 3) {
      user::log("[Train %d] Sensor hit with payload = 3\r\n", (int)id_);
      hit_stop_sensor = true;
      return;
   }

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
   mm_per_tick last_velocity = double(deltaX) / double(deltaT);
   if (last_velocity > 8.0) {
      last_velocity = get_speed_estimate();
   }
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
      user::log("[Train %d] dX = %lldmm dT = %lldticks\r\n", (int)id_, int64_t(deltaX),
                int64_t{deltaT});
      dump();
   }
   on_next_sub_segment();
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
            case CoFunc::ResumeSequence:
               task = coro_resume_sequence();
               break;
            case CoFunc::StopSequence:
               task = coro_stop_sequence();
               break;
            default: // Unknown function
               throw std::runtime_error{"Unknown coroutine called"};
         }
         tasks_.add(task);
         break;
      }
      case SequenceCommand::Op::CO_RESUME: // Handled by notify(...)
         break;
      default: // Not a coroutine op, just ignore it
         return;
   }
}

void Train::on_user_new_sequence(tid_t caller, SerializedSequenceT buf, bool blocking) {
   if (user_seq_.present) {
      user::log("[Train %d] Warning: A pending user sequence that will be replaced.\r\n", (int)id_);
   }
   user_seq_.present = true;
   user_seq_.blocking = blocking;
   user_seq_.caller = caller;
   user_seq_.seq.deserialize(buf);
   tasks_.add(coro_run_user_sequence());
   tasks_.notify(TrainEvent::USER_NEW_SEQUENCE);
}

bool Train::try_route_from_stopped(TrackIt dest_it, bool reverse_only) {
   auto [st, fn] = cur_segment_;
   auto& track = TrackGraph::inst();
   TrackGraph::RouteStart src{{}, st.get_reverse()};
   if (!reverse_only) src.forward = fn;

   auto result = track.dijkstra(id_, src, dest_it);
   auto route = result.route_it;
   if (!route) return false;

   // Handling like train just placed in the reversed segment
   // Since this function is invoked when train is stopped, so cur_segment_ is
   // guaranteed to be consist of two consecutive iterators (aka sub-segment)
   if (result.reverse) {
      // Since we have reversed, it does not matter if we hit the stop sensor
      // from last time, so reset it
      hit_stop_sensor = false;

      // Update current segment
      cur_segment_.first = TrackIt(fn.get_reverse(), route.sw_state());
      cur_segment_.second = TrackIt(st.get_reverse(), route.sw_state());

      // Update segment reservation
      track.pop_all_segments(id_);
      track.push_segment(id_, cur_segment_);

      // Send Marklin reverse cmd
      putc(0x0F, marklin_);
      putc(id_, marklin_);
      fflush(marklin_);
      // Some trains (like 54) need this delay
      user::services::delay(1_ticks);
   } else {
      // Update current segment
      cur_segment_.first = TrackIt(st, route.sw_state());
      cur_segment_.second = TrackIt(fn, route.sw_state());
   }

   // Update other train states
   cur_state_.cur_route = route;
   k_state_.last_sensor = cur_segment_.first;

   user::log("[Train %d] Update cur_segment_ from [%s:%s] to [%s:%s]\r\n", (int)id_, st.name(),
             fn.name(), cur_segment_.first.name(), cur_segment_.second.name());

   return true;
}

int Train::on_user_train_control(TrainControl ctl) {
   auto& track = TrackGraph::inst();
   if (ctl.cmd.set_speed_level) {
      // Did the user give us garbage?
      if (!(ctl.new_speed_level >= 0 && ctl.new_speed_level <= 14)) {
         return -1;
      }
      cur_state_.target_speed_level = ctl.new_speed_level;
   }
   if (ctl.cmd.set_destination) {
      // Route to the sensor that the offset is from, this is bound to be
      // unambiguous unless the user gave us garbage (then it is not normalizable)
      auto [sensor, offset_mm] = ctl.new_destination;
      auto dest_it = track.get_sensor(sensor);
      auto dest_pos = dest_it.to_norm_pos(mm_t{offset_mm});
      if (!dest_pos) return -1;
      // Handle train stopped differently than train moving
      if (k_state_.speed_level == 0) {
         // Possible switch state update will be performed in this method
         if (!try_route_from_stopped(dest_it)) return -1;
         cur_state_.terminal = dest_pos;
      } else {
         RouteSt src{cur_segment_.second, {}};
         auto route = track.dijkstra(id_, src, dest_it).route_it;
         if (!route) return -1;
         cur_state_.cur_route = route;
         cur_state_.terminal = dest_pos;
         // Update the segment end since we will update the switches in the future
         // segment reservation
         cur_segment_.first = TrackIt(cur_segment_.first, route.sw_state());
         cur_segment_.second = TrackIt(cur_segment_.second, route.sw_state());
      }
   }
   return 0;
}

int Train::on_location_changed(NodeId node) {
   int id = node.num_id;
   char name[3]{node.str_id[0], node.str_id[1], 0};
   if (is_log_enabled(LogType::TrainDetails)) {
      user::log("[Train %d] Request locate at %s%d\r\n", (int)id_, name, id);
   }

   // Figure out where the train should be located
   TrackIt it;
   if (name[0] == 'E' && name[1] == 'N') {
      it = TrackGraph::inst().get_boundary(id, false);
   } else if (name[0] >= 'A' && name[0] <= 'E') {
      SensorId sensor_id{.bank = name[0], .index = (unsigned char)id};
      it = TrackGraph::inst().get_sensor(sensor_id);
   } else {
      return -1;
   }

   // Forcibly reset the train's route and position tracking
   k_state_.last_sensor = it;
   cur_state_.cur_route = it;
   cur_segment_.first = it;
   cur_segment_.second = ++it;
   bool valid = TrackGraph::inst().push_segment(id_, cur_segment_);
   if (!valid) {
      throw std::runtime_error{"Locate failed: Start segment is occupied!"};
   }
   return 0;
}

void Train::on_switch_mode_change() {
   // Clear the route of the train
   // next_req_state_ = RouteInfo{.target_speed_level = 0, .cur_route = k_state_.last_sensor};
   user::log("Warning: This is not supported\r\n");
}

void Train::on_sensor_miss(SensorId id, uint8_t payload) {
   user::log("[Train %d] Missed sensor: %c%d, Payload = %d\r\n", (int)id_, id.bank, (int)id.index,
             (int)payload);

   switch (payload) {
      case 0:
         // Do nothing
         break;
      case 1:
         // Update train position
         on_next_sub_segment();
         break;
      case 2:
         throw std::runtime_error{"Missed sensor with payload = 2 should not be handled"};
      case 3:
         // Do nothing
         break;
      default:
         // Unknown payload
         user::log("[Train %d] Unknown payload: %d\r\n", (int)id_, (int)payload);
         break;
   }
}

//===----------------------------------------------------------------------===//
// Train helper functions
//===----------------------------------------------------------------------===//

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

void Train::on_next_sub_segment() {
   // Release the last sub-segment
   auto& track = TrackGraph::inst();
   track.pop_segment(id_);
   ++cur_segment_.first;

   // If we overstep our boundary, try to reserve the next one. Otherwise, stop.
   if (cur_segment_.first == cur_segment_.second) {
      user::log("[Train %d] Overstepped its reserved segments\r\n", (int)id_);
      Segment next_seg{cur_segment_.first, ++cur_segment_.second};
      bool success = track.push_segment(id_, next_seg);
      auto new_sw = cur_state_.cur_route.seg_sw_state(track.sw_state(), next_seg);
      update_switches(new_sw, false);
      if (!success) {
         set_train_speed(0);
         throw std::runtime_error("Train overstepped its segments!\r\n");
      }
   }

   if (is_log_enabled(LogType::TrainDetails)) {
      auto it = cur_segment_.first;
      user::log("[Train %d] At [%s:%s (%s)]\r\n", (int)id_, it.name(), (++it).name(),
                cur_segment_.second.name());
   }
}

//===----------------------------------------------------------------------===//
// Train kinematics
//===----------------------------------------------------------------------===//

mm_t Train::compute_stop_distance(double v0) const {
   const double alpha = get_alpha_estimate(v0);
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] alpha = %f\r\n", (int)id_, alpha);
   }
   const double dX = v0 * v0 * alpha;
   return mm_t{int64_t(dX)};
}

std::optional<NormPos> Train::compute_stop_point(Segment seg, mm_t dX) const {
   const auto [seg_st, seg_fn] = seg;
   // Grab the segment before the last one that is at least dX away
   TrackIt last = seg_st;
   for (auto it = seg_st; it != seg_fn && it.distance_to(seg_fn) > dX; ++it) last = it;
   // Calculate the difference
   const mm_t offset = std::max(mm_t{0}, last.distance_to(seg_fn) - dX);
   return last.to_norm_pos(offset);
}

double Train::get_alpha_estimate(double v0) const {
   auto& train_alpha = alpha_table.at(id_);
   if (v0 <= train_alpha.begin()->first) return train_alpha.begin()->first;
   if (v0 >= train_alpha.rbegin()->first) return train_alpha.rbegin()->first;

   auto upper = train_alpha.upper_bound(v0);
   auto lower = std::prev(upper);

   double x1 = lower->first;
   double y1 = lower->second;
   double x2 = upper->first;
   double y2 = upper->second;

   return y1 + (y2 - y1) * (v0 - x1) / (x2 - x1);
}

double Train::get_speed_estimate() const {
   // FIXME(kevin): Use calibration data here.
   return (cur_state_.target_speed_level / 14.0) * 5.5 /* mm/tick */;
}

void Train::process_stop_sw(Segment seg) {
   const auto [st, fn] = seg;
   auto& track = TrackGraph::inst();
   if (!track.do_contain_merge(seg)) return;

   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Segment [%s:%s] contains merge\r\n", (int)id_, st.name(), fn.name());
   }
   auto fn_rev = fn.get_reverse();
   auto st_rev = st.get_reverse();
   auto result = track.dijkstra(id_, {fn_rev, {}}, st_rev);
   auto route = result.route_it;
   if (!route) {
      user::log("[Train %d] Cannot route from %s back to %s\r\n", (int)id_, fn.name(), st.name());
      throw std::runtime_error("Routing from segment end to start is impossible");
   }
   auto new_sw = route.seg_sw_state(track.sw_state(), {fn_rev, st_rev});
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Old sw: %u, new sw: %u\r\n", (int)id_, track.sw_state().value(),
                new_sw.value());
   }
   update_switches(new_sw, false);
}
