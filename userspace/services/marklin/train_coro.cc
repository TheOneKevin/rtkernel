#include <user/rpc.h>

#include <experimental/coroutine>
#include <optional>

#include "corolib.h"
#include "marklin.h"
#include "rpc_wrapper/interface.h"
#include "track_graph.h"
#include "train.h"

namespace rpc_pub = rpc_wrapper::marklin;
using namespace rpc_wrapper::marklin::_;
using Segment = TrackGraph::Segment;
using NormPos = TrackGraph::NormPos;
using TrackIt = TrackGraph::iterator;
using TrackItType = TrackIt::Type;

//===----------------------------------------------------------------------===//
// Coroutine helpers, involved with building sequences etc.
//===----------------------------------------------------------------------===//

static bool operator==(std::optional<NormPos> const& a, TrackIt const& b) {
   return a.has_value() && (a->it() == b);
}

cxx::generator<Train::ReservationInfo> Train::coh_reserve_next(double v0, mm_t dX) {
   auto it = cur_segment_.second;
   auto& tg = TrackGraph::inst();
   bool is_terminal = false;

   if (cur_state_.stop) co_return;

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
      co_yield {success, seg};
      if (overwrite) {
         it = cur_segment_.second;
         seg = {cur_segment_.first, it};
      } else {
         cur_segment_.second = it;
      }

      // It is up to the user to ensure the segment is reserved here
      user::log("Overwrite: %s, Update switches for segment [%s:%s]\r\n",
                overwrite ? "true" : "false", seg.first.name(), seg.second.name());
      auto new_sw = cur_state_.cur_route.seg_sw_state(tg.sw_state(), seg);
      update_switches(new_sw, false);

      // Check if the segment's end is the terminus
      if (fn == cur_state_.terminal || fn.type() == TrackItType::EXIT) {
         is_terminal = true;
         break;
      }
   } while (cur_segment_.first.distance_to(it) < dX && it != cur_state_.terminal);

   // If we've reached the final segment reservation, then let's compute stopping
   if (is_terminal) {
      auto pt = compute_stop_point(cur_segment_, dX);
      if (pt) {
         // Sensor + maybe delay
         auto sensor = pt->it().to_sensor();
         tick_t delay = 0_ticks;
         if (v0 > 0) {
            delay = tick_t{uint64_t(std::round(std::abs(double(pt->offset()) / v0)))};
         }
         if (is_log_enabled(LogType::TrainDetails)) {
            user::log("Approaching final segment: %s + %ld ticks (%ld mm)\r\n", pt->it().name(),
                      delay, pt->offset());
         }
         cur_state_.stop = StopInfo{sensor, delay};
      } else {
         // No sensor or delay, stop immediately
         cur_state_.stop = StopInfo{std::nullopt, 0_ticks};
         if (is_log_enabled(LogType::TrainDetails)) {
            user::log("Approaching final segment: null + 0 ticks\r\n");
         }
      }
   }
}

EventAwaitable Train::coh_resume_sequence() {
   bool should_stop = false;
   // We have a stop request, but no sensor, so this segment is the stop segment
   should_stop |= cur_state_.stop && !cur_state_.stop->sensor;
   // We have a stop request, and we've hit the sensor node
   should_stop |= cur_state_.stop && cur_state_.stop->sensor == cur_segment_.first.to_sensor();
   // Either stop the train, or wait for the next sensor in the segment
   seq_.reset();
   seq_.add(SequenceCommand::SET_SPEED(cur_state_.target_speed_level));
   if (should_stop) {
      seq_.add(SequenceCommand::CO_CALL(CoFunc::StopSequence));
   } else {
      auto it = cur_segment_.first;
      auto s = (++it).to_sensor();
      ensure_value(s, "Next segment node is not a sensor.");
      seq_.add(SequenceCommand::WAIT_FOR_SENSOR(s.value(), tick_t{20_s}, 1));
      seq_.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
   }
   return upload(seq_);
}

//===----------------------------------------------------------------------===//
// Train coroutines
//===----------------------------------------------------------------------===//

TrainTask Train::coro_wait_for_sequence() {
   if (is_log_enabled(LogType::TrainDetails)) {
      user::log("Wait for sequence called\r\n");
   }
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
   seq_.reset();
   if (cur_state_.stop) {
      if (!(cur_state_.stop->delay < 0_ticks)) {
         seq_.add(SequenceCommand::DELAY(cur_state_.stop->delay));
      }
   }
   seq_.add(SequenceCommand::SET_SPEED(0));
   seq_.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));

   cur_state_.reset();
   auto it = cur_segment_.first;
   while (++it != cur_segment_.second) on_next_segment();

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
   double v0 = get_speed_estimate(cur_state_.target_speed_level);
   mm_t dX = compute_stop_distance(v0);
   k_state_.last_stop_dist_estimate = dX;

   // Finally, we wait to reserve all the segments
   const int max_try = 6;
   auto& track = TrackGraph::inst();

   for (auto [success, seg] : coh_reserve_next(v0, dX)) {
      overwrite = false;
      if (success) continue;
      int try_count = 0;
      while (!track.push_segment(id_, seg)) {
         user::log("Current segment is [%s:%s]\r\n", cur_segment_.first.name(),
                   cur_segment_.second.name());
         auto new_sw = cur_state_.cur_route.seg_sw_state(track.sw_state(), seg);
         update_switches(new_sw, false);
         seq_.reset();
         seq_.add(SequenceCommand::DELAY(tick_t{1_s}));
         seq_.add(SequenceCommand::CO_RESUME());
         co_await upload(seq_);
         if (try_count++ >= max_try) break;
      }

      user::log("Train %d reservation timeout, try to reverse\r\n", id_);
      if (try_count >= max_try) {
         auto [st, fn] = cur_segment_;
         auto new_seg = Segment{};
         if (cur_state_.terminal) {
            TrackGraph::RouteStart src{{}, fn.get_reverse()};
            auto result = track.dijkstra(src, cur_state_.terminal.value().it());
            auto route_st = result.route_it;
            if (!route_st) continue;
            auto route_fn = route_st;
            ++route_fn;
            new_seg = Segment{route_st, route_fn};
            cur_state_.cur_route = new_seg.first;
         } else {
            new_seg = Segment{fn.get_reverse(), st.get_reverse()};
         }
         putc(0x0F, marklin_);
         putc(id_ & 0xFF, marklin_);
         fflush(marklin_);
         track.pop_all_segments(id_);
         track.push_segment(id_, new_seg);
         auto new_sw = cur_state_.cur_route.seg_sw_state(track.sw_state(), seg);
         update_switches(new_sw, false);
         cur_segment_ = new_seg;
         k_state_.last_sensor = new_seg.first;
         overwrite = true;
         user::log("New cur_segment_ = [%s:%s]\r\n", cur_segment_.first.name(),
                   cur_segment_.second.name());
      }
   }
   overwrite = false;

   // Now, we let the train continue
   co_await coh_resume_sequence();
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
   double v0 = k_state_.average_last_velocity;
   mm_t dX = compute_stop_distance(v0);
   k_state_.last_stop_dist_estimate = dX;

   /**
    * Reserve next segments. The `cur_segment_` is updated automatically.
    * If the reservation fails, stop the train. Then, `ResumeSequence`
    * will reserve all remaining the segments whilst the train is stopped.
    */
   if (!cur_state_.stop) {
      for (auto [success, seg] : coh_reserve_next(v0, dX)) {
         if (success) continue;
         user::log("Train %d is waiting to reserve segments\r\n", id_);
         seq_.reset();
         seq_.add(SequenceCommand::SET_SPEED(0));
         auto it = cur_segment_.first;
         for (++it; it != cur_segment_.second; ++it) {
            auto s = it.to_sensor();
            if (!s) break;
            seq_.add(SequenceCommand::WAIT_FOR_SENSOR(s.value(), tick_t{2_s}, 0));
         }
         seq_.add(SequenceCommand::CO_CALL(CoFunc::ResumeSequence));
         co_await upload(seq_);
         co_return;
      }
   }

   // Now, we let the train continue
   co_await coh_resume_sequence();
   co_return;
}
