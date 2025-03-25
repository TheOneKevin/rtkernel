#include "train.h"

#include <user/rpc.h>
#include <user/services.h>

#include <cassert>
#include <exception>
#include <experimental/coroutine>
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
        coro_state_{},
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
   return coro_state_.events.await(TrainEvent::CORO_COMMAND);
}

void Train::dump() const {
   user::log("id=%d sl=%d avg_v=%fmm/tick est_t=%lldus err=%lldus @ %s\r\n", //
             (int)id_, cur_state_.speed_level, k_state_.average_last_velocity,
             k_state_.estimated_next_arrival, k_state_.last_arrival_time_error,
             k_state_.last_sensor.name());
}

std::pair<TrackIt, TrackIt> Train::cur_segment() const {
   // TODO(kevin): Segment tracking logic
}

std::optional<std::pair<TrackIt, TrackIt>> Train::next_segment(mm_t dX) const {
   // TODO(kevin): Segment tracking logic
   return std::nullopt;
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
   // Resume all coroutines waiting on us
   is_sequencer_deferred_ = true;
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
         internal_run_coro(task);
         break;
      }
      case SequenceCommand::Op::CO_RESUME: {
         coro_state_.events.notify(TrainEvent::CORO_COMMAND);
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
   internal_run_coro(coro_run_user_sequence());
   coro_state_.events.notify(TrainEvent::USER_NEW_SEQUENCE);
}

void Train::on_user_train_control(TrainControl ctl) {
   RouteInfo ri{};
   if(next_req_state_) ri = next_req_state_.value();
   if(ctl.cmd.set_speed_level) {
      // TODO(kevin): New speed level
      auto new_speed = ctl.new_speed_level;
   }
   if(ctl.cmd.set_destination) {
      // TODO(frank): New route calculation
      auto new_dest = ctl.new_destination;
      // For example,
      ri.cur_route = TrackIt();
      // Note the cur_route must start at the cur_state_.last_sensor
   }
   next_req_state_ = ri;
}

int Train::on_location_changed(NodeId node) {
   char* name = node.str_id;
   int id = node.num_id;
   user::log("%d %c%c%d\r\n", (int)id_, name[0], name[1], id);
   TrackIt it;
   if (name[0] == 'E' && name[1] == 'N') {
      it = TrackGraph::inst().get_boundary(id, false, 0).normalize().it();
   } else if (name[0] >= 'A' && name[0] <= 'E') {
      SensorId x{.bank = name[0], .index = (unsigned char)id};
      it = TrackGraph::inst().get_sensor(x, 0).normalize().it();
   } else {
      user::log("warning: unknown location node\r\n");
      return -1;
   }
   // Forcibly reset the train's route and position tracking
   k_state_.last_sensor = it;
   cur_state_.cur_route = it;
   return 0;
}

void Train::on_switch_mode_change() {
   // Clear the route of the train
   next_req_state_ = RouteInfo {
      .speed_level = -1,
      .cur_route = k_state_.last_sensor
   };
}

//===----------------------------------------------------------------------===//
// Train kinematic modelling
//===----------------------------------------------------------------------===//

mm_t Train::compute_stop_distance(double v0) const {
   // TODO(kevin): Adjust this alpha value here
   const double alpha = 0.5;
   const double dX = v0 * v0 * alpha;
   return mm_t{int64_t(dX)};
}

std::optional<NormPos> Train::compute_stop_point(NormPos stop, double v0) const {
   const mm_t dX = compute_stop_distance(v0);
   // TODO(frank): Offset stop by -dX
   return std::nullopt;
}

std::optional<NormPos> Train::compute_stop_point(TrackIt stop, double v0) const {
   // TODO(frank): Special-case of compute_stop_point(NormPos, double)
   return std::nullopt;
}

Train::TemporalPos Train::compute_seq_pos(NormPos p, double v0) const {
   const double dX = double(int64_t(p.offset()));
   const us_t dt = us_t{uint64_t(std::abs(v0 * dX))};
   auto sensor = p.it().to_sensor();
   ensure_value(sensor, "Tried to compute a the temporal position of a non-sensor p");
   return TemporalPos{
         .sensor = sensor.value(),
         .delay = tick_t{dt},
   };
}

//===----------------------------------------------------------------------===//
// Train private helper functions
//===----------------------------------------------------------------------===//

static std::string get_exception_text(std::exception_ptr& eptr) {
   if (!eptr) {
      throw std::bad_exception();
   }
   try {
      std::rethrow_exception(eptr);
   } catch (const std::exception& e) {
      return e.what();
   } catch (const std::string& e) {
      return e;
   } catch (const char* e) {
      return e;
   } catch (...) {
      return "who knows";
   }
}

void Train::internal_gc_coro() {
   for (auto& t : coro_state_.tasks) {
      std::coroutine_handle<> handle{t};
      bool destroy = false;
      if (t.promise().error.has_value()) {
         auto eptr = t.promise().error.value();
         user::log("Exception in coroutine [%p] caught: %s\r\n", handle.address(),
                   get_exception_text(eptr).c_str());
         destroy = true;
      } else if (handle.done()) {
         destroy = true;
      }
      if (destroy) {
         user::log("Destroying coroutine [%p]\r\n", handle.address());
         handle.destroy();
      }
   }
}

void Train::internal_run_coro(TrainTask task) {
   std::coroutine_handle<> handle{task};
   user::log("Created coroutine [%p]\r\n", handle.address());
   coro_state_.tasks.push_back(task);
   internal_gc_coro();
}
