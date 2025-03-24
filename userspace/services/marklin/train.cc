#include "train.h"

#include <user/rpc.h>
#include <user/services.h>

#include <cassert>
#include <optional>
#include <stdexcept>

#include "corolib.h"
#include "marklin.h"
#include "rpc_wrapper/marklin.h"
#include "track_graph.h"

using NormPos = TrackGraph::NormPos;
using TrackIt = TrackGraph::iterator;
using SequenceCommand = rpc_wrapper::marklin::_::SequenceCommand;
using CoFunc = rpc_wrapper::marklin::_::SequenceCommand::CoFunc;
using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;
using Sequencer = rpc_wrapper::marklin::_::Sequencer;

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
        next_req_state_{std::nullopt} {
   set_train_speed(0);
}

int Train::set_location(char name[3], int id) {
   user::log("%d %s %d\r\n", (int)id_, name, id);
   if (name[0] == 'E' && name[1] == 'N') {
      auto nit = TrackGraph::inst().get_boundary(id, false, 0).normalize();
      k_state_.last_sensor = nit.it();
   } else if (name[0] >= 'A' && name[0] <= 'E') {
      SensorId x{.bank = name[0], .index = id};
      k_state_.last_sensor = TrackGraph::inst().get_sensor(x, 0).normalize().it();
   } else {
      user::log("warning: unknown location node\r\n");
      return -1;
   }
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

Train::SequenceAwaitable Train::upload(Sequencer& seq) {
   static SerializedSequenceT buf{};
   if (!seq.validate()) {
      throw std::runtime_error{"Tried to upload invalid sequence :("};
   }
   if (!is_sequencer_deferred_) {
      throw std::runtime_error{"Called upload() when sequencer is not deferred"};
   }
   buf.resize(0);
   seq.deserialize(buf);
   seq.reset();
   user::rpc::defer_reply<seq::CoroNotify>(sequencer_.get_tid(), buf);
   return SequenceAwaitable(*this);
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
   // Dump it
   user::log("dX = %lldmm dT = %lldticks\r\n", int64_t(deltaX), int64_t{deltaT});
   dump();
}

void Train::on_coro_command(SequenceCommand::Op op, CoFunc fn_id) {
   // ...
}

//===----------------------------------------------------------------------===//
// Train kinematic modelling
//===----------------------------------------------------------------------===//

mm_t Train::compute_stop_distance(double v0) const {
   const double alpha = 0.5;
   const double dX = v0 * v0 * alpha;
   return mm_t{int64_t(dX)};
}

std::optional<NormPos> Train::compute_stop_point(NormPos stop, double v0) const {
   const mm_t dX = compute_stop_distance(v0);
   // FIXME(kevin): Wait for frank to fix this
   return std::nullopt;
}

Train::TemporalPos Train::compute_seq_pos(NormPos p, double v0) const {
   const double dX = double(int64_t(p.offset()));
   const us_t dt = us_t{uint64_t(std::abs(v0 * dX))};
   auto sensor = p.it().to_sensor();
   ensure_value(sensor, "Tried to compute a the temporal position of a non-sensor p");
   return TemporalPos {
      .sensor = sensor.value(),
      .delay = tick_t{dt},
   };
}
