#include <user/rpc.h>

#include <experimental/coroutine>
#include <optional>

#include "marklin.h"
#include "rpc_wrapper/interface.h"
#include "track_graph.h"
#include "train.h"

using namespace rpc_wrapper::marklin::_;
namespace rpc_pub = rpc_wrapper::marklin;

TrainTask Train::coro_wait_for_sequence() {
   user::log("Wait for sequence called\r\n");
   // Wait for the coro_run_user_sequence() to be called
   co_await tasks_.await(TrainEvent::USER_NEW_SEQUENCE);
   co_return;
}

TrainTask Train::coro_run_user_sequence() {
   if (!user_seq_.present) co_return;
   // Wait for the sequence to be uploaded before resuming
   co_await upload(user_seq_.seq);
   if (user_seq_.blocking) {
      user::rpc::defer_reply<rpc_pub::ReplaceSequenceAndWait>(user_seq_.caller);
   }
   co_return;
}

TrainTask Train::coro_move_one_segment() {
   Sequencer seq{};
   TrackGraph& track = TrackGraph::inst();
   seq.reset();

   // Check to see if there is new user route and speed uploaded
   if (next_req_state_) {
      if (next_req_state_->speed_level != -1) {
         cur_state_.speed_level = next_req_state_->speed_level;
      }
      if (next_req_state_->cur_route && next_req_state_->terminal) {
         cur_state_.cur_route = next_req_state_->cur_route;
         cur_state_.terminal = next_req_state_->terminal;
         k_state_.last_sensor.update_sw_state(cur_state_.cur_route.sw_state());
         reservation_end_.update_sw_state(cur_state_.cur_route.sw_state());
      }
      next_req_state_ = std::nullopt;
   }

   TrackIt it = k_state_.last_sensor;
   const auto v0 = k_state_.average_last_velocity;

   // If we have a destination and it is within the reservation, we can stop the train
   while (cur_state_.terminal) {
      if (it == cur_state_.terminal) {
         // TODO: stop exactly with the offset
         const double dX = static_cast<double>(int64_t(k_state_.last_sensor.distance_to(it)));
         const double dt = (v0 == 0) ? 0.0 : std::abs(dX / v0);
         const tick_t delay_tick = tick_t{uint64_t(std::round(dt))};
         cur_state_.terminal = std::nullopt;

         seq.add(SequenceCommand::DELAY(delay_tick));
         seq.add(SequenceCommand::SET_SPEED(0));
         seq.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
         co_await upload(seq);

         // Leaving current segment
         track.pop_segment(id_);
         co_return;
      }
      if (it == reservation_end_) break;
      ++it;
   }

   // Otherwise keep going and process the next stop point
   it = k_state_.last_sensor;
   const auto curr_it = it;
   const auto next_it = ++it;
   const auto saved_speed_level = cur_state_.speed_level;
   const auto stop_pos = compute_stop_point(next_it, v0);
   user::log("Train %u, New stop point: %s(%lld), ReserveEnd: %s\r\n", (int)id_, stop_pos.name(),
             int64_t(stop_pos.offset()), reservation_end_.name());

   // Check if the stop pos is beyond our reservation end
   // If it does, we need to reserve new segments till we cover the stop point
   while (true) {
      if (it == reservation_end_) {
         // If the reservation fails, stop the tain and keep trying until it succeeds
         const auto new_end = ++stop_pos.it();
         while (!track.push_segments(id_, reservation_end_, new_end)) {
            user::log("Train %u, Reservation waiting\r\n", (int)id_);
            seq.add(SequenceCommand::SET_SPEED(0));
            seq.add(SequenceCommand::DELAY(tick_t{1_s}));
            seq.add(SequenceCommand::CO_RESUME());
            co_await upload(seq);
         }
         reservation_end_ = new_end;
         break;
      }
      if (it == stop_pos.it()) break;
      ++it;
   }

   // Update switches in the next segment
   // clang-format off
   it = next_it;
   const auto next_next_it = ++it;
   auto route_sw_state = 
      cur_state_.cur_route.seg_sw_state(track.sw_state(), Segment{next_next_it});
   // clang-format on
   if (route_sw_state.value() != track.sw_state().value()) {
      user::log("Train %u, Switch state changed: %u -> %u\r\n", (int)id_, track.sw_state().value(),
                route_sw_state.value());
   }
   update_switches(route_sw_state, true);

   // Segment is available and reserved, now move to the next segment
   const auto next_sensor = next_it.to_sensor();
   ensure_value(next_sensor, "Train will be overrun past the exit node!");
   seq.add(SequenceCommand::SET_SPEED(saved_speed_level));
   seq.add(SequenceCommand::WAIT_FOR_SENSOR(next_sensor.value()));
   seq.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
   co_await upload(seq);

   // Leaving current segment
   track.pop_segment(id_);
   co_return;
}
