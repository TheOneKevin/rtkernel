#include <experimental/coroutine>
#include <optional>

#include "corolib.h" // IWYU pragma: keep
#include "marklin.h"
#include "rpc_wrapper/marklin.h"
#include "track_graph.h"

using namespace rpc_wrapper::marklin::_;

Train::CoroReturn Train::coro_wait_for_sequence() {
   // TODO
   co_return;
}

Train::CoroReturn Train::coro_move_one_segment() {
   Sequencer seq{};
   seq.reset();

   // We have entered the new segment, so pop the old segment
   TrackGraph::inst().pop_segment(id_);

   // Calculate the decision point of this segment
   const auto [seg_st, seg_fn] = cur_segment();
   const auto v0 = k_state_.average_last_velocity;
   const auto stop_pos = compute_stop_point(seg_fn, v0);
   ensure_value(stop_pos, "Train cannot be stopped!");
   const auto stop_pos_t = compute_seq_pos(stop_pos.value(), v0);

   // Move train to the decision point
   {
      auto it = k_state_.last_sensor;
      auto sensor = it.to_sensor();
      // Move past the sensors up until the decision point's sensor
      while (sensor != stop_pos_t.sensor) {
         // Must be normalizable otherwise we're in trouble
         ensure_value(sensor, "Un-normalizable pre-stop-position sensor!");
         // Sequence to wait for the next sensor to pass
         seq.add(SequenceCommand::WAIT_FOR_SENSOR(sensor.value()));
         sensor = (++it).to_sensor();
      }
      // Move up to the decision point and its delay
      seq.add(SequenceCommand::WAIT_FOR_SENSOR(stop_pos_t.sensor));
      seq.add(SequenceCommand::DELAY(stop_pos_t.delay));
      seq.add(SequenceCommand::CO_RESUME());
      co_await upload(seq);
   }

   // Check to see if there is new user route and speed uploaded
   if (next_req_state_ != std::nullopt) {
      // TODO: Update the route and speed here
   }

   // Grab the next segment and see if this is the last segment
   const auto next_seg = next_segment();
   if (next_seg == std::nullopt) {
      // TODO: exact stopping
      // This is the last segment, so stop the train and wait for user input
      seq.add(SequenceCommand::SET_SPEED(0));
      seq.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
      co_await upload(seq);
   } else {
      // If this is not the last segment, then continue onto the next segment
      const auto [seg2_st, seg2_fn] = next_seg.value();
      // Next segment unavailable, stop the train and wait
      if (!TrackGraph::inst().try_push_segment(id_, seg2_st, seg2_fn)) {
         seq.add(SequenceCommand::SET_SPEED(0));
         co_await upload(seq);
      }
      // Segment is available and reserved, so move to the next segment
      const auto next_sensor = seg2_st.to_sensor();
      ensure_value(next_sensor, "Train will be overrun past the exit node!");
      seq.add(SequenceCommand::SET_SPEED(cur_state_.speed_level));
      seq.add(SequenceCommand::WAIT_FOR_SENSOR(next_sensor.value()));
      seq.add(SequenceCommand::CO_CALL(CoFunc::MoveOneSegment));
      co_await upload(seq);
   }
   co_return;
}
