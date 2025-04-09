#include "train.h"

#include <user/rpc.h>
#include <user/services.h>

#include <cassert>
#include <cstdio>
#include <experimental/coroutine>
#include <optional>
#include <stdexcept>

#include "corolib.h"
#include "marklin.h"
#include "measure_data.inc"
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
   if (k_state_.speed_level == 0 && speed > 0) {
      k_state_.last_sensor_time = user::services::time();
   }
   // Update the current speed
   k_state_.speed_level = speed;
}

void Train::dump() const {
   user::log("id=%d sl=%d avg_v=%fmm/tick est_t=%lldus err=%lldus @ %s, Xstop=%ld\r\n", //
             (int)id_, k_state_.speed_level, k_state_.average_last_velocity,
             k_state_.estimated_next_arrival, k_state_.last_arrival_time_error,
             k_state_.last_sensor.name(), k_state_.last_stop_dist_estimate);
}

//===----------------------------------------------------------------------===//
// Train event handlers
//===----------------------------------------------------------------------===//

void Train::on_next_sensor_hit(tick_t when, uint8_t) {
   using mm_per_tick = double;
   if (!k_state_.last_sensor) return;
   // Do speed calculations here. We have to be careful with the iterator ++
   // operator as it will modify the iterator.
   auto it = k_state_.last_sensor;
   const auto last_sensor = it;
   const auto cur_sensor = ++it;
   const auto next_sensor = ++it;
   const mm_t deltaX = last_sensor.distance_to(cur_sensor) - k_state_.last_sensor_offset;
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
   k_state_.last_sensor_offset = mm_t{0};
   k_state_.average_last_velocity = last_velocity;
   k_state_.last_sensor_time = when;
   k_state_.last_arrival_time_error = arrival_error;
   k_state_.estimated_next_arrival = next_arrival;
   if (is_log_enabled(LogType::TrainKinematics)) {
      user::log("dX = %lldmm dT = %lldticks\r\n", int64_t(deltaX), int64_t{deltaT});
      dump();
   }
   on_next_segment();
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

bool Train::try_route_from_stopped(TrackIt dest_it, bool try_reverse) {
   auto [st, fn] = cur_segment_;
   auto& tg = TrackGraph::inst();
   // Since the train is stopped, must route from start
   Segment route_seg;
   TrackGraph::RouteStart src{st, {}};
   if (try_reverse) src.reverse = fn.get_reverse();
   auto result = tg.dijkstra(src, dest_it);
   {
      auto route_st = result.route_it;
      if (!route_st) return false;
      auto route_fn = route_st;
      ++route_fn;
      route_seg = Segment{route_st, route_fn};
   }
   // If the train route is reversed, try to reserve the backwards segment
   // Otherwise, update both the segments and update switches
   bool reserved = true;
   if (result.reverse) {
      reserved = tg.push_segment(id_, route_seg);
   } else {
      cur_segment_ = route_seg;
      cur_state_.cur_route = route_seg.first;
      k_state_.last_sensor = route_seg.first;
      user::log("Routing gives segment [%s - %s]\r\n", cur_segment_.first.name(),
                cur_segment_.second.name());
      return true;
   }
   // If we succeed in reserving the segment, reverse the train and update
   // the current segment iterator
   if (result.reverse && reserved) {
      putc(0x0F, marklin_);
      putc(id_ & 0xFF, marklin_);
      fflush(marklin_);
      tg.pop_all_segments(id_);
      tg.push_segment(id_, route_seg);
      auto new_sw = cur_state_.cur_route.seg_sw_state(tg.sw_state(), route_seg);
      update_switches(new_sw, false);
      cur_segment_ = route_seg;
      cur_state_.cur_route = route_seg.first;
      k_state_.last_sensor = route_seg.first;
      k_state_.last_sensor_offset = route_seg.first.distance_to(route_seg.second);
      user::log("Routing gives segment [%s - %s]\r\n", cur_segment_.first.name(),
                cur_segment_.second.name());
      return true;
   }
   // Otherwise, we failed (reserve & unable to reserve). Try to route
   // in the forward direction...
   return try_route_from_stopped(dest_it, false);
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
         if (!try_route_from_stopped(dest_it, true)) {
            return -1;
         }
         auto new_sw = cur_state_.cur_route.seg_sw_state(track.sw_state(), cur_segment_);
         update_switches(new_sw, false);
         cur_state_.terminal = dest_pos;
      } else {
         auto result = track.dijkstra({cur_segment_.second, {}}, dest_it);
         auto route = result.route_it;
         if (!route) return -1;
         cur_state_.cur_route = route;
         cur_state_.terminal = dest_pos;
         // Push the new iterator so we know to swap the switch states when the
         // segment's first iterator reaches to the point
         cur_segment_.second = TrackIt(cur_segment_.second, route.sw_state());
         if (!cur_state_.future_routes.empty() &&
             cur_state_.future_routes.back() == cur_segment_.second) {
            cur_state_.future_routes.back() = cur_segment_.second;
         } else {
            cur_state_.future_routes.push(cur_segment_.second);
            if (is_log_enabled(LogType::TrainDebug)) {
               user::log("Added iterator swap point %s (SW 0x%X)\r\n", cur_segment_.second.name(),
                         cur_segment_.second.sw_state().value());
            }
         }
      }
   }
   return 0;
}

int Train::on_location_changed(NodeId node) {
   int id = node.num_id;
   char name[3]{node.str_id[0], node.str_id[1], 0};
   if (is_log_enabled(LogType::TrainDetails)) {
      user::log("Request locate train %d at %s%d\r\n", (int)id_, name, id);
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
   bool enable_bullet_phys = payload == 1;
   user::log("Train %d missed sensor: %c%d, Payload = %d\r\n", (int)id_, id.bank, (int)id.index,
             (int)payload);
   if (enable_bullet_phys) {
      on_next_segment();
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

void Train::on_next_segment() {
   auto& track = TrackGraph::inst();
   // Release the last segment
   track.pop_segment(id_);
   ++cur_segment_.first;
   // Is it time to replace the iterator?
   if (!cur_state_.future_routes.empty() &&
       cur_segment_.first == cur_state_.future_routes.front()) {
      cur_segment_.first = cur_state_.future_routes.front();
      if (is_log_enabled(LogType::TrainDebug)) {
         user::log("Reached iterator swap point %s - (SW 0x%X)\r\n", cur_segment_.first.name(),
                   cur_state_.future_routes.front().sw_state().value());
      }
      cur_state_.future_routes.pop();
   }
   // If we overstep our boundary, try to reserve the next one. Otherwise, stop.
   if (cur_segment_.first == cur_segment_.second) {
      user::log("Train %d has overstepped its reserved segments\r\n", id_);
      if (cur_state_.target_speed_level > 0) {
         Segment next_seg{cur_segment_.first, ++(++cur_segment_.second)};
         bool ok = track.push_segment(id_, next_seg);
         auto new_sw = cur_state_.cur_route.seg_sw_state(track.sw_state(), next_seg);
         update_switches(new_sw, false);
         if (!ok) {
            set_train_speed(0);
            throw std::runtime_error("Train overstepped its segments!\r\n");
         }
      }
   }
   if (is_log_enabled(LogType::TrainDetails)) {
      user::log("id=%d [%s - %s]\r\n", (int)id_, cur_segment_.first.name(),
                cur_segment_.second.name());
   }
}

//===----------------------------------------------------------------------===//
// Train kinematics
//===----------------------------------------------------------------------===//

mm_t Train::compute_stop_distance(double v0) const {
   const double alpha = get_alpha_estimate(v0);
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("alpha = %f\r\n", alpha);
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

double Train::get_speed_estimate(int SL) const {
   // FIXME(kevin): Use calibration data here.
   return (cur_state_.target_speed_level / 14.0) * 5.5 /* mm/tick */;
}
