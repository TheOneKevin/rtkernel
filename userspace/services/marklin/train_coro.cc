#include <user/rpc.h>
#include <user/services.h>

#include <cstdint>
#include <experimental/coroutine>
#include <optional>

#include "core/constants.h"
#include "corolib.h"
#include "marklin.h"
#include "rpc_wrapper/interface.h"
#include "track_graph.h"
#include "train.h"

namespace rpc_pub = rpc_wrapper::marklin;
using namespace rpc_wrapper::marklin::_;
using TrackIt = TrackGraph::iterator;
using TrackItType = TrackIt::Type;
using NormPos = TrackGraph::NormPos;
using Segment = TrackGraph::Segment;
using RouteSt = TrackGraph::RouteStart;

//===----------------------------------------------------------------------===//
// Coroutine helpers, involved with building sequences etc.
//===----------------------------------------------------------------------===//

static bool operator==(std::optional<NormPos> const& a, TrackIt const& b) {
   return a.has_value() && (a->it() == b);
}

cxx::generator<Train::ReservationInfo> Train::coh_reserve_next(double v0, mm_t dX) {
   auto& track = TrackGraph::inst();
   auto it = cur_segment_.second;
   auto old_end = cur_segment_.second;
   bool is_terminal = false;
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Enter coh_reserve_next, old_end: %s, v0 = %f, dX = %ld\r\n", (int)id_,
                old_end.name(), v0, int64_t(dX));
   }

   if (cur_state_.stop) {
      co_return;
   }

   if (it == cur_state_.terminal) {
      is_terminal = true;
   }

   while (old_end.distance_to(it) < dX && !is_terminal) {
      // Construct the next segment
      auto st = it;
      auto fn = ++it;
      Segment seg{st, fn};

      // Let the user know if we've reserved it, and which segment
      bool success = track.push_segment(id_, seg);
      co_yield {success, seg};

      // If we wanna overrite the iterator due to reverse
      if (overwrite) {
         it = cur_segment_.second;
         old_end = cur_segment_.second;
         seg = cur_segment_;
      } else {
         cur_segment_.second = it;
      }

      if (is_log_enabled(LogType::TrainDebug)) {
         user::log("[Train %d] Overwrite: %s, it: %s, old_end: %s, seg: [%s:%s]\r\n", (int)id_,
                   overwrite ? "true" : "false", it.name(), old_end.name(), seg.first.name(),
                   seg.second.name());
      }

      // We have reserve this segment, it's safe to change the switches within it
      auto new_sw = cur_state_.cur_route.seg_sw_state(track.sw_state(), seg);
      update_switches(new_sw, false);
      if (is_log_enabled(LogType::TrainDebug)) {
         user::log("[Train %d] Update sw_state to %u in [%s:%s]\r\n", (int)id_, new_sw.value(),
                   seg.first.name(), seg.second.name());
      }

      // Check if the segment's end is the terminus
      if (fn == cur_state_.terminal || fn.type() == TrackItType::EXIT) {
         is_terminal = true;
         process_stop_sw(seg);
         break;
      }
   }

   if (!is_terminal) {
      co_return;
   }

   // Compute stopping if we've reached the final segment
   auto stop_pos = compute_stop_point({cur_segment_.first, it}, dX);
   if (stop_pos) {
      // Sensor + maybe delay
      auto sensor = stop_pos->it().to_sensor();
      tick_t delay = 0_ticks;
      if (v0 > 0) {
         delay = tick_t{uint64_t(std::round(std::abs(double(stop_pos->offset()) / v0)))};
      }
      if (is_log_enabled(LogType::TrainDetails)) {
         user::log("[Train %d] Approaching final segment: %s + %ld ticks (%ld mm)\r\n", (int)id_,
                   stop_pos->it().name(), delay, stop_pos->offset());
      }
      cur_state_.stop = StopInfo{sensor, delay};
   } else {
      // No sensor or delay, stop immediately
      cur_state_.stop = StopInfo{std::nullopt, 0_ticks};
      if (is_log_enabled(LogType::TrainDetails)) {
         user::log("[Train %d] Approaching final segment: null + 0 ticks\r\n", (int)id_);
      }
   }

   co_return;
}

EventAwaitable Train::coh_resume_sequence(TrackIt old_end) {
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Enter coh_resume_sequence, old_end = %s\r\n", (int)id_, old_end.name());
   }

   seq_.reset();
   seq_.add(SequenceCommand::SET_SPEED(cur_state_.target_speed_level));

   if (cur_state_.stop) {
      seq_.add(SequenceCommand::CO_CALL(CoFunc::StopSequence));
   } else {
      auto it = cur_segment_.first;
      for (++it;; ++it) {
         auto sensor = it.to_sensor();
         ensure_value(sensor, "Next segment node is not a sensor");
         seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{0_s}, 2));
         if (it == old_end) break;
      }
      seq_.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
   }

   return upload(seq_);
}

//===----------------------------------------------------------------------===//
// Train coroutines
//===----------------------------------------------------------------------===//

TrainTask Train::coro_wait_for_sequence() {
   user::log("[Train %d] Wait for sequence called\r\n", (int)id_);
   // Wait for the coro_run_user_sequence() to be called
   co_await tasks_.await(TrainEvent::USER_NEW_SEQUENCE);
   co_return;
}

TrainTask Train::coro_run_user_sequence() {
   if (!user_seq_.present) co_return;
   // Wait for the sequence to be uploaded before resuming
   user_seq_.present = false;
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
 * - Train's cur_state_.stop StopInfo is populated such that train does not
 *   cross the segment boundary, and it reaches the terminal.
 *
 * - Last segment is reserved, no more segments.
 * - cur_state_.stop != std::nullopt
 *
 * Postcondition:
 *
 * - Train does not cross the final segment boundary.
 *
 * - Train is at SL 0
 *
 * - Train's cur_state_ RoutInfo is reset
 *
 */
TrainTask Train::coro_stop_sequence() {
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Enter coro_stop_sequence\r\n", (int)id_);
   }
   seq_.reset();

   // If we stop from the stationary, try best to move to the target sensor
   // FIXME(frank): Haven't tested this yet
   if (k_state_.speed_level == 0) {
      user::log("Try best to move to the target sensor from stationary\r\n");
      seq_.add(SequenceCommand::SET_SPEED(5));
      auto it = cur_segment_.first;
      for (++it; it != cur_segment_.second; ++it) {
         auto sensor = it.to_sensor();
         ensure_value(sensor, "Next segment node is not a sensor");
         seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{0_s}, 2));
      }
      seq_.add(SequenceCommand::SET_SPEED(0));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      cur_state_.reset();
      co_await upload(seq_);
      co_return;
   }

   // No sensor to stop, we need to stop immediately
   if (!cur_state_.stop->sensor) {
      seq_.add(SequenceCommand::SET_SPEED(0));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      co_await upload(seq_);
      co_return;
   }

   auto stop_sensor = cur_state_.stop->sensor.value();
   auto it = cur_segment_.first;
   auto first_sensor = it.to_sensor();

   // If segment start is not the stop sensor, we need to wait for sensors till
   // we hit the stop sensor
   if (first_sensor && first_sensor != stop_sensor) {
      for (++it;; ++it) {
         auto sensor = it.to_sensor();
         ensure_value(sensor, "Next segment node is not a sensor");
         seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{0_s}, 2));
         if (sensor == stop_sensor) break;
      }
   }

   // Wait for the delay then set speed to 0
   if (cur_state_.stop->delay >= 0_ticks) {
      auto delay = (cur_state_.stop->delay >= tick_t{150_ms})
                         ? (cur_state_.stop->delay - tick_t{150_ms})
                         : 0_ticks;
      seq_.add(SequenceCommand::DELAY(delay));
   }
   seq_.add(SequenceCommand::SET_SPEED(0));
   cur_state_.reset();

   // Now hopefully we can hit all the remaining sensors in the segment
   for (++it;; ++it) {
      auto sensor = it.to_sensor();
      ensure_value(sensor, "Next segment node is not a sensor");
      if (it == cur_segment_.second) {
         // FIXME(frank): what should we do if we overstep the terminal?
         // user::log("[Train %d] Hit seg end %s, will skip to wait for it later\r\n", (int)id_,
         //           it.name());
         // seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{8_s}, 3));
         break;
      } else {
         seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{5_s}, 0));
      }
   }
   seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));

   co_await upload(seq_);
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
TrainTask Train::coro_resume_sequence() {
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Enter coro_resume_sequence\r\n", (int)id_);
   }

   // If we don't command the train to move, then just bail out and await
   // further commands.
   if (cur_state_.target_speed_level == 0) {
      seq_.reset();
      seq_.add(SequenceCommand::SET_SPEED(0));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      co_await upload(seq_);
      co_return;
   }

   // Since the train is at speed 0, we estimate the starting speed
   double v0 = get_speed_estimate();
   mm_t dX = compute_stop_distance(v0);
   k_state_.last_stop_dist_estimate = dX;

   // Finally, we wait to reserve all the segments
   const int max_try = 10;
   auto& track = TrackGraph::inst();
   auto old_end = cur_segment_.second;

   for (auto [success, seg] : coh_reserve_next(v0, dX)) {
      // Reserve the overwrite flag
      overwrite = false;
      if (success) continue;

      int try_count = 0;
      while (!track.push_segment(id_, seg)) {
         seq_.reset();
         seq_.add(SequenceCommand::DELAY(tick_t{1_s}));
         seq_.add(SequenceCommand::CO_RESUME());
         co_await upload(seq_);
         if (try_count++ >= max_try) break;
      }

      if (try_count < max_try) continue;
      if (is_log_enabled(LogType::TrackReservation)) {
         user::log("[Train %d] Reservation timeout\r\n", (int)id_);
      }

      // Handling like train just placed in the reversed segment
      // We cannot guarantee the train's position when we stop it from moving,
      // so we need to rely on last_sensor to determine the current sub-segment
      auto it = k_state_.last_sensor;
      auto st = it;
      auto fn = ++it;
      cur_segment_ = {st, fn};

      // We need to overwrite coh_reserve_next
      overwrite = true;

      // If we have a destination, we need to re-route to it
      // If fail, we only can wait and has no choice
      user::log("[Train %d] teriminal: %s\r\n", (int)id_,
                cur_state_.terminal ? cur_state_.terminal->name() : "null");
      if (cur_state_.terminal) {
         if (!try_route_from_stopped(cur_state_.terminal->it(), true)) {
            try_count = 0;
            continue;
         }
         old_end = cur_segment_.second;

      } else {
         // Update current segment
         cur_segment_.first = fn.get_reverse();
         cur_segment_.second = st.get_reverse();
         // Update segment reservation
         track.pop_all_segments(id_);
         track.push_segment(id_, cur_segment_);
         // Update last sensor
         k_state_.last_sensor = cur_segment_.first;

         // Send Marklin reverse cmd
         putc(0x0F, marklin_);
         putc(id_, marklin_);
         fflush(marklin_);
         // Some trains (like 54) need this delay
         user::services::delay(1_ticks);

         user::log("[Train %d] Update cur_segment_ from [%s:%s] to [%s:%s]\r\n", (int)id_,
                   st.name(), fn.name(), cur_segment_.first.name(), cur_segment_.second.name());
      }
   }

   // Reset overwrite flag
   overwrite = false;

   // Now, we let the train continue
   co_await coh_resume_sequence(old_end);
   co_return;
}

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
   if (is_log_enabled(LogType::TrainDebug)) {
      user::log("[Train %d] Enter coro_move_one_segment\r\n", (int)id_);
   }

   if (cur_state_.stop) {
      co_await coh_resume_sequence(cur_segment_.second);
      co_return;
   }

   /**
    * Reserve next segments. The `cur_segment_` is updated automatically.
    * If the reservation fails, stop the train. Then, `ResumeSequence`
    * will reserve all remaining the segments whilst the train is stopped.
    */
   double v0 = k_state_.average_last_velocity;
   double est_v0 = get_speed_estimate();
   if (v0 < est_v0) {
      v0 = (v0 + est_v0) / 2;
   }
   mm_t dX = compute_stop_distance(v0);
   auto old_end = cur_segment_.second;
   k_state_.last_stop_dist_estimate = dX;

   for (auto [success, seg] : coh_reserve_next(v0, dX)) {
      if (success) continue;
      process_stop_sw(cur_segment_);

      // We failed on the reservation, cur_segment_ will be at the end of the last
      // successful reserved segment, we need to stop in front of it
      // Since we need to reverse, we do not wanna stop on a segment with merge
      mm_t dX = compute_stop_distance(v0);
      auto stop_pos = compute_stop_point(cur_segment_, dX);
      seq_.reset();

      if (stop_pos) {
         auto sensor = stop_pos->it().to_sensor();
         tick_t delay = tick_t{uint64_t(std::round(std::abs(double(stop_pos->offset()) / v0)))};
         // Stop earlier in case our estimation is not accurate, we must not pass
         // the segment boundary
         delay = (delay >= tick_t{225_ms}) ? (delay - tick_t{225_ms}) : 0_ticks;
         seq_.add(SequenceCommand::DELAY(delay));
      }
      seq_.add(SequenceCommand::SET_SPEED(0));

      // These on-route sensors are expected to be triggered, but it is not guaranteed
      // since our estimation may be wrong. Thus we do nothing if we miss them to keep
      // the last_sensor correct
      auto it = k_state_.last_sensor;
      for (++it;; ++it) {
         auto sensor = it.to_sensor();
         if (!sensor) break;
         if (it == cur_segment_.second) {
            // FIXME(frank): what should we do if we overstep the terminal?
            // user::log("[Train %d] Hit seg end %s, will skip to wait for it later\r\n", (int)id_,
            //           it.name());
            // seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{8_s}, 3));
            break;
         } else {
            seq_.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value(), tick_t{5_s}, 0));
         }
      }
      seq_.add(SequenceCommand::CO_CALL(CoFunc::ResumeSequence));
      co_await upload(seq_);
      co_return;
   }

   // Now, we let the train continue
   co_await coh_resume_sequence(old_end);
   co_return;
}
