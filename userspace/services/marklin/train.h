#pragma once

#include <optional>

#include "rpc_wrapper/marklin.h"
#include "track_graph.h"

class Train {
   using NormPos = TrackGraph::NormPos;
   using SequenceType = rpc_wrapper::marklin::_::SequenceCommand::Type;
   using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;

public: // Public API functions here
   Train() : sequencer_{tid_t::INVALID} {}
   Train(int id, FILE* marklin, tid_t sequencer)
         : marklin_{marklin}, state_{}, sequencer_{sequencer}, next_seq_type_{std::nullopt} {
      state_.id = id;
      set_train_speed(0);
   }

   /**
    * @brief Tell the train it's own location. This is required when the train
    * is initially placed on the tracks. `name` is either `EN` for an entry
    * node or one of `[A-E]` for sensors. The `id` is the numerical identifier.
    */
   int set_location(char name[3], int id);

   /**
    * @brief Gets the associated sequencer's TID
    */
   tid_t sequencer() const { return sequencer_.get_tid(); }

   /**
    * @brief Override the train speed with the given `speed`
    *
    * @param speed Must be in [0, 14]
    */
   void set_train_speed(unsigned speed);

   /**
    * @brief Called when the train triggers the next sensor.
    */
   void notify_next_sensor_hit(tick_t when);

   /**
    * @brief Uploads a sequence of the given type to the train. Will check if
    * `next_seq_type_` is compatible with the sequence. This is a reply to the
    * `seq::GetNewSequence` RPC call.
    */
   void upload_sequence(SequenceType, SerializedSequenceT);

   /**
    * @brief Called by the sequencer when the GET_NEW_SEQUENCE instruction is
    * executed. If the call blocks, the sequence request will be put into
    * `next_seq_type_` (can only wait for 1 sequence at a time).
    */
   void get_new_sequence(SequenceType);

   /**
    * @brief Dumps the current internal state of the train into the terminal
    */
   void dump() const;

private: // Data structures here
   /**
    * @brief A position on the track the sequencer can understand
    */
   struct SeqPos {
      SensorId sensor;
      tick_t delay;
   };

private: // Train kinematic modelling here
   /**
    * @brief Given the train's speed `v0` at the time the train issues the
    * `speed = 0` command, returns the distance the train will continue to
    * move until it's real velocity is zero.
    */
   mm_t compute_stop_distance(int64_t v0) const;

   /**
    * @brief Given a point and a (persumed) constant velocity of the train,
    * return the earliest point the train must issue `speed = 0` such that
    * the train stops before the `stop` point. See also `compute_stop_distance`.
    * 
    * If the point cannot be normalized (expressed as sensor + positive offset),
    * then `std::nullopt` is returned.
    */
   std::optional<NormPos> compute_stop_point(NormPos stop, int64_t v0) const;

   /**
    * @brief Given a normalized position (sensor + positive offset), return a
    * sequencer position (sensor + delay) assuming the train travels at a
    * constant velocity `v0`.
    */
   SeqPos compute_seq_pos(NormPos, int64_t v0) const;

private: // Sequence generating functions here
   void get_stop_sequence();
   void get_try_reserve_sequence();
   void get_route_sequence();

private:
   FILE* marklin_;
   /// @brief Properties of the train travelling
   struct State {
      uint8_t id;
      int speed_level;
      /// @brief Measured velocity of the last sensor-sensor segment
      double average_last_velocity;
      /// @brief Estimated arrival time of the next sensor
      tick_t estimated_next_arrival;
      /// @brief Delta between the estimated arrival and actual arrival
      tick_t last_arrival_time_error;
      /// @brief Last sensor that was hit
      TrackGraph::iterator last_sensor;
      /// @brief Time the last sensor was hit
      tick_t last_sensor_time;
   } state_;
   /// @brief If present, the assigned terminal point of the train
   std::optional<NormPos> terminal_pos_;
   /// @brief The sequencer client associated with this train
   user::rpc::client sequencer_;
   /// @brief If occupied, the type of sequence the sequencer is waiting for
   std::optional<SequenceType> next_seq_type_;
};
