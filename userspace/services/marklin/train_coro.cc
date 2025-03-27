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
   seq.reset();

   // We have entered the new segment, so pop the old segment
   TrackGraph::inst().pop_segment(id_);

   // Calculate the decision point of this segment
   const auto [seg_st, seg_fn] = cur_segment();
   const auto v0 = k_state_.average_last_velocity * 1.5;
   const auto stop_pos = compute_stop_point(seg_fn, v0);
   ensure_value(stop_pos, "Train cannot be stopped!");
   const auto stop_pos_t = compute_seq_pos(stop_pos.value(), v0);
   char buf[16];
   if (stop_pos_t.sensor) {
      sprintf(buf, "%c%d", stop_pos_t.sensor.value().bank, (int)stop_pos_t.sensor.value().index);
   } else {
      sprintf(buf, "%s", seg_st.name());
   }
   user::log("Train %d entered segment [%s:%s] with stop [%s + %d ticks]\r\n", (int)id_,
             seg_st.name(), seg_fn.name(), buf, stop_pos_t.delay);

   // Move train to the decision point.
   {
      // Grab the next sensor after this one
      auto it = k_state_.last_sensor;
      auto sensor = it.to_sensor();
      // If the stop point is WRT our last sensor, we only need to delay
      // Move past the sensors up until the decision point's sensor
      while (sensor != stop_pos_t.sensor && stop_pos_t.sensor) {
         // Must be normalizable otherwise we're in trouble
         ensure_value(sensor, "Un-normalizable pre-stop-position sensor!");
         // Sequence to wait for the next sensor to pass
         seq.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value()));
         sensor = (++it).to_sensor();
      }
      // Move up to the decision point and its delay
      if (stop_pos_t.sensor && stop_pos_t.sensor != k_state_.last_sensor.to_sensor()) {
         seq.add(SequenceCommand::WAIT_FOR_SENSOR(stop_pos_t.sensor.value()));
      }
      seq.add(SequenceCommand::DELAY(stop_pos_t.delay));
      seq.add(SequenceCommand::CO_RESUME());
      co_await upload(seq);
   }

   // Check to see if there is new user route and speed uploaded
   if (next_req_state_) {
      cur_state_.cur_route = next_req_state_.value().cur_route;
      cur_state_.terminal = next_req_state_.value().terminal;
      // Let next_segment() start from here the new route's starting point, which
      // is guaranteed to be equal (in node, but not switches) to the end of the
      // current segment.
      cur_segment_ = TrackGraph::Segment{cur_state_.cur_route, cur_state_.cur_route};
      next_req_state_ = std::nullopt;
   }

   // Grab the next segment and see if this is the last segment
   const auto next_dX = compute_stop_distance(v0);
   auto cur_seg_it = cur_segment_.second;
   bool finish = false;
   const auto next_seg_st = cur_seg_it;
   if (cur_seg_it == cur_state_.terminal) {
      finish = true;
   } else {
      ++cur_seg_it;
      if (cur_seg_it != cur_state_.terminal) ++cur_seg_it;
   }
   std::optional<TrackGraph::Segment> next_seg = std::nullopt;
   if (!finish) next_seg = {next_seg_st, cur_seg_it};
   if (finish) {
      // TODO(kevin): exact stopping
      // This is the last segment, so stop the train and wait for user input
      seq.add(SequenceCommand::SET_SPEED(0));
      seq.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      co_await upload(seq);
   } else {
      // If this is not the last segment, then continue onto the next segment
      const auto [seg2_st, seg2_fn] = next_seg.value();
      const auto saved_speed = cur_state_.speed_level;
      // Next segment unavailable, stop the train and wait
      while (!TrackGraph::inst().push_segment(id_, next_seg.value())) {
         seq.add(SequenceCommand::SET_SPEED(0));
         seq.add(SequenceCommand::DELAY(tick_t{1_s}));
         seq.add(SequenceCommand::CO_RESUME());
         co_await upload(seq);
      }
      // Update switches in the next segment
      auto route_sw_state = cur_state_.cur_route.sw_state_in_segment(
            next_seg.value(), k_state_.last_sensor.sw_state());
      update_switches(route_sw_state, true);
      // Segment is available and reserved, so move to the next segment
      const auto next_sensor = seg2_st.to_sensor();
      ensure_value(next_sensor, "Train will be overrun past the exit node!");
      seq.add(SequenceCommand::SET_SPEED(saved_speed));
      seq.add(SequenceCommand::WAIT_FOR_SENSOR(next_sensor.value()));
      seq.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
      co_await upload(seq);
      cur_segment_ = next_seg.value();
   }
   co_return;
}
