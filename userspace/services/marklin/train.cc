#include "train.h"

#include <cassert>
#include <optional>
#include <stdexcept>

#include "marklin.h"
#include "track_graph.h"
#include "user/services.h"

using NormPos = TrackGraph::NormPos;
using SequenceType = rpc_wrapper::marklin::_::SequenceCommand::Type;

/**
 * @brief Returns true if `lhs` is subset of `rhs`
 */
static bool is_sequence_type_subset(SequenceType lhs, SequenceType rhs) {
   if (rhs == SequenceType::ANY_SEQUENCE) return true;
   return rhs == lhs;
}

void Train::set_train_speed(unsigned speed) {
   // Check arguments
   if (speed > 14 || speed < 0) {
      throw std::invalid_argument{"speed level must be within [0, 14]"};
   }
   // Send the train speed command
   std::putc(speed & 0xFF, marklin_);
   std::putc(state_.id, marklin_);
   std::fflush(marklin_);
   // If the train was stationary, update the initial measurement
   if(state_.speed_level == 0 && speed > 0) {
      state_.last_sensor_time = user::services::time();
   }
   // Update the current speed
   state_.speed_level = speed;
}

int Train::set_location(char name[3], int id) {
   user::log("%d %s %d\r\n", (int)state_.id, name, id);
   if (name[0] == 'E' && name[1] == 'N') {
      auto nit = TrackGraph::inst().get_boundary(id, false, 0).normalize();
      state_.last_sensor = nit.it();
   } else if (name[0] >= 'A' && name[0] <= 'E') {
      state_.last_sensor = TrackGraph::inst()
                                 .get_sensor(SensorId{.bank = name[0], .index = id}, 0)
                                 .normalize()
                                 .it();
   } else {
      user::log("warning: unknown location node\r\n");
      return -1;
   }
   return 0;
}

void Train::notify_next_sensor_hit(tick_t when) {
   using mm_per_tick = double;
   if (!state_.last_sensor) return;
   // Do speed calculations here. We have to be careful with the iterator ++
   // operator as it will modify the iterator.
   auto it = state_.last_sensor;
   const auto last_sensor = it;
   const auto cur_sensor = ++it;
   const auto next_sensor = ++it;
   const mm_t deltaX = last_sensor.distance_to(cur_sensor);
   // Then, the velocity is in mm/tick
   const tick_t deltaT = when - state_.last_sensor_time;
   user::log("deltaX = %lld mm\r\n", int64_t(deltaX));
   user::log("deltaT = %lld ticks\r\n", int64_t{deltaT});
   if(deltaT == 0_ticks) {
      return;
   }
   const mm_per_tick last_velocity = double(deltaX) / double(deltaT);
   // And we can estimate the next arrival time
   const tick_t arrival_error = when - state_.estimated_next_arrival;
   tick_t next_arrival = 0_ticks;
   if (next_sensor) {
      const auto next_deltaX = cur_sensor.distance_to(next_sensor);
      const auto next_deltaT = double(next_deltaX) / last_velocity;
      const auto next_deltaT_abs = tick_t{uint64_t(std::abs(next_deltaT))};
      next_arrival = when + next_deltaT_abs;
   }
   // Update the current state
   ++state_.last_sensor;
   state_.average_last_velocity = last_velocity;
   state_.last_sensor_time = when;
   state_.last_arrival_time_error = arrival_error;
   state_.estimated_next_arrival = next_arrival;
   // Dump it
   dump();
}

void Train::dump() const {
   user::log("id=%d sl=%d avg_v=%f mm/tick est_t=%lld us e=%lld us id=%s\r\n", (int)state_.id,
             state_.speed_level, state_.average_last_velocity, state_.estimated_next_arrival,
             state_.last_arrival_time_error, state_.last_sensor.name());
}

void Train::upload_sequence(SequenceType type, SerializedSequenceT seq) {
   if (!next_seq_type_.has_value()) return;
   if (!is_sequence_type_subset(type, next_seq_type_.value())) return;
   next_seq_type_ = std::nullopt;
   user::rpc::defer_reply<seq::GetNewSequence>(sequencer_.get_tid(), seq);
}

void Train::get_new_sequence(SequenceType type) {
   assert(next_seq_type_ == std::nullopt);
   next_seq_type_ = type;
   switch (type) {
      case SequenceType::STOP_SEQUENCE:
         get_stop_sequence();
         break;
      default:
         break;
   }
}

mm_t Train::compute_stop_distance(int64_t v0) const {
   // ...
}

std::optional<NormPos> Train::compute_stop_point(NormPos stop, int64_t v0) const {
   // ...
}

Train::SeqPos Train::compute_seq_pos(NormPos, int64_t v0) const {
   // ...
}

void Train::get_stop_sequence() {
   // ...
}

void Train::get_try_reserve_sequence() {
   // ...
}

void Train::get_route_sequence() {
   // Get the next sensor
   auto it = state_.last_sensor;
   const auto next_sensor_it = ++it;
   const auto next_sensor = next_sensor_it.to_sensor();
   if (terminal_pos_->it() == next_sensor_it) {
      // Train has reached terminal position

   } else if (next_sensor.has_value()) {
      // Train has a next sensor in route

   } else {
      // Train has reached end of tracks (is this an error?)
   }
}
