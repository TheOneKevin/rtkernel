#include <user/rpc.h>

#include <experimental/coroutine>
#include <optional>

#include "marklin.h"
#include "rpc_wrapper/interface.h"
#include "track_graph.h"
#include "train.h"

namespace rpc_pub = rpc_wrapper::marklin;
using namespace rpc_wrapper::marklin::_;
using Segment = TrackGraph::Segment;
using TrackItType = TrackGraph::iterator::Type;

cxx::generator<Train::ReservationInfo> Train::reserve_next_segments(mm_t dX) {
   auto it = cur_segment_.second;
   auto& tg = TrackGraph::inst();
   do {
      // Construct the next segment
      auto st = it;
      auto fn = ++it;
      Segment seg{st, fn};

      // Check if we've wrapped around
      if (it == cur_segment_.first) {
         break;
      }

      // Let the user know if we've reserved it, and which segment
      bool success = tg.push_segment(id_, seg);
      bool is_terminal = (fn == cur_state_.terminal) || (fn.type() == TrackItType::EXIT);
      co_yield {success, is_terminal, seg};
      cur_segment_.second = it;

      // It is up to the user to ensure the segment is reserved here
      auto new_sw = cur_state_.cur_route.seg_sw_state(tg.sw_state(), seg);
      update_switches(new_sw, false);

      // Check if the segment's end is the terminus
      if (is_terminal) {
         break;
      }
   } while (cur_segment_.first.distance_to(it) < dX && it != cur_state_.terminal);
}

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

/**
 * @brief
 *
 * Precondition:
 *
 * - Train is SL = 0
 *
 * - Train is wholly in a reserved segment. The segment length only needs to be
 *   only as long as the physical train, independent of the past/future speeds.
 *
 * Postcondition:
 *
 * - Train is at target SL
 *
 * - Train has reserved the next segment(s). The number of segments will depend
 *   on the stop distance, calculated from the estimated target velocity.
 */
TrainTask Train::coro_startup_sequence() {
   // If we don't command the train to move, then just bail out and await
   // further commands.
   if (cur_state_.target_speed_level == 0) {
      seq_.reset();
      seq_.add(SequenceCommand::SET_SPEED(0));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      co_await upload(seq_);
      co_return;
   }

   // If the last dX estimate is zero, then try to have a better estimate
   // based off the estimated target velocity.
   mm_t last_dX = k_state_.last_stop_dist_estimate;
   // FIXME(kevin): Use calibration data here.
   if (last_dX == 0) {
      double est_v0 = (cur_state_.target_speed_level / 14.0) * 5.5 /* mm/tick */;
      last_dX = compute_stop_distance(est_v0);
      k_state_.last_stop_dist_estimate = last_dX;
   }

   // Finally, we wait to reserve all the segments
   {
      mm_t dX = compute_stop_distance(k_state_.average_last_velocity);
      k_state_.last_stop_dist_estimate = dX;
      for (auto [success, terminal, seg] : reserve_next_segments(dX)) {
         if (success) continue;
         while (!TrackGraph::inst().push_segment(id_, seg)) {
            seq_.reset();
            seq_.add(SequenceCommand::DELAY(tick_t{1_s}));
            seq_.add(SequenceCommand::CO_RESUME());
            co_await upload(seq_);
         }
      }
   }

   // Now, we let the train continue
   {
      auto it = cur_segment_.first;
      auto s = (++it).to_sensor();
      ensure_value(s, "Next segment node is not a sensor.");
      seq_.reset();
      seq_.add(SequenceCommand::SET_SPEED(cur_state_.target_speed_level));
      seq_.add(SequenceCommand::WAIT_FOR_SENSOR(s.value(), tick_t{20_s}, 1));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
      co_await upload(seq_);
   }
   co_return;
}

TrainTask Train::coro_stop_sequence() { co_return; }

/**
 * @brief
 *
 * Precondition:
 *
 * - Train is at SL > 0
 *
 * - Train has just hit the sensor at the start of this segment, and so wholly
 *   left the last segment.
 *
 * - Train has enough room to stop at the start of this segment, so that
 *   the train always stops within it's reserved segments.
 *
 * Postcondition (if returning to this coroutine):
 *
 * - Train is at SL > 0
 *
 * - Train is primed to hit start sensor of next segment, where the start
 *   sensor is equal to the end sensor of the current segment.
 *
 * - Train has released the last segment
 *
 */
TrainTask Train::coro_move_one_segment() {
   bool did_reserve_final_segment = false;
   mm_t dX = compute_stop_distance(k_state_.average_last_velocity);
   k_state_.last_stop_dist_estimate = dX;

   // Try to reserve the next segment
   if (!cur_state_.stop) {
      // Reserve next segments. Note that if we fail, the cur segment is still
      // updated with the newly reserved segments.
      for (auto [success, terminal, seg] : reserve_next_segments(dX)) {
         did_reserve_final_segment = terminal;
         if (success) continue;
         // If the reservation fails, stop the train and call the startup sequence
         // which will continue to try and reserve the segments.
         user::log("Train %d is waiting to reserve segments\r\n", id_);
         seq_.reset();
         seq_.add(SequenceCommand::SET_SPEED(0));
         auto it = cur_segment_.first;
         for (++it; it != cur_segment_.second; ++it) {
            auto s = it.to_sensor();
            if (!s) break;
            seq_.add(SequenceCommand::WAIT_FOR_SENSOR(s.value(), tick_t{2_s}, 0));
         }
         seq_.add(SequenceCommand::CO_CALL(CoFunc::StartupSequence));
         co_await upload(seq_);
         co_return;
      }
   }

   // If we've reached the final segment reservation, then let's compute stopping
   if (did_reserve_final_segment) {
      auto pt = compute_stop_point(dX);
      if (pt) {
         // Sensor + maybe delay
         auto sensor = pt->it().to_sensor();
         tick_t delay = 0_ticks;
         double v0 = k_state_.average_last_velocity;
         if (v0 > 0) {
            delay = tick_t{uint64_t(std::round(std::abs(double(pt->offset()) / v0)))};
         }
         user::log("Approaching final segment: %s + %d ticks\r\n", pt->it().name(), delay);
         cur_state_.stop = StopInfo{sensor, delay};
      } else {
         // No sensor or delay, stop immediately
         cur_state_.stop = StopInfo{std::nullopt, 0_ticks};
         user::log("Approaching final segment: null + 0 ticks\r\n");
      }
   }

   bool should_stop = false;
   // We have a stop request, but no sensor, so this segment is the stop segment
   should_stop |= cur_state_.stop && !cur_state_.stop->sensor;
   // We have a stop request, and we've hit the sensor node
   should_stop |= cur_state_.stop && cur_state_.stop->sensor == cur_segment_.first.to_sensor();

   // Either stop the train, or wait for the next sensor in the segment
   if (should_stop) {
      seq_.reset();
      if (!(cur_state_.stop->delay < 0_ticks)) {
         seq_.add(SequenceCommand::DELAY(cur_state_.stop->delay));
      }
      seq_.add(SequenceCommand::SET_SPEED(0));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      co_await upload(seq_);
   } else {
      auto it = cur_segment_.first;
      auto s = (++it).to_sensor();
      ensure_value(s, "Next segment node is not a sensor.");
      seq_.reset();
      seq_.add(SequenceCommand::SET_SPEED(cur_state_.target_speed_level));
      seq_.add(SequenceCommand::WAIT_FOR_SENSOR(s.value(), tick_t{20_s}, 1));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
      co_await upload(seq_);
   }
   co_return;
}
