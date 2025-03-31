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
        reservation_end_{},
        next_req_state_{std::nullopt},
        user_seq_{} {
   set_train_speed(0);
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

   // Initially reserve two segments, otherwise we cannot guarantee the train will
   // stop before the third segment if we fail on reserving the the third one when
   // we entering the second one
   TrackIt src = it;
   TrackIt dest = ++(++it);
   bool success = TrackGraph::inst().push_segments(id_, src, dest);
   if (!success) {
      throw std::runtime_error{"Locate failed: Start segment is occupied!"};
   }
   reservation_end_ = dest;

   return 0;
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
   auto& track = TrackGraph::inst();
   RouteInfo ri{};

   if (ctl.cmd.set_speed_level) {
      ri.speed_level = ctl.new_speed_level;
   }
   if (ctl.cmd.set_destination) {
      auto [sensor, offset_mm] = ctl.new_destination;
      auto dest_it = track.get_sensor(sensor);
      TrackIt last_sensor_it = k_state_.last_sensor;
      // Start from the next iterator we are going to hit since we should not
      // change anything within current segment 
      ri.cur_route = track.dijkstra(++last_sensor_it, dest_it);
      dest_it.update_sw_state(ri.cur_route.sw_state());
      // TODO: How to deal with the offset? (allow pass or not pass a switch node?)
      ri.terminal = dest_it;
   }
   next_req_state_ = ri;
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

Train::NormPos Train::compute_stop_point(TrackIt stop_from, double v0) const {
   const mm_t dX = compute_stop_distance(v0);
   const auto stop_point = stop_from.to_norm_pos(dX);
   ensure_value(stop_point, "new stop point is beyond the track exit");
   return stop_point.value();
}
