#pragma once

#include <experimental/coroutine>
#include <optional>

#include "corolib.h"
#include "rpc_wrapper/interface.h"
#include "rpc_wrapper/marklin.h"
#include "track_graph.h"
#include "user/syscalls.h"

class Train {
   using NormPos = TrackGraph::NormPos;
   using TrackIt = TrackGraph::iterator;
   using SequenceCommand = rpc_wrapper::marklin::_::SequenceCommand;
   using CoFunc = rpc_wrapper::marklin::_::SequenceCommand::CoFunc;
   using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;
   using Sequencer = rpc_wrapper::marklin::_::Sequencer;
   using NodeId = rpc_wrapper::marklin::NodeId;

public: // Constructors, destructors and operators here
   Train(uint8_t id, FILE* marklin, tid_t sequencer);

public: // Public API functions here
   /**
    * @brief 
    */
   int on_location_changed(NodeId);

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
    * @brief Coroutine call to upload a sequence. Will block the caller coro
    * until the sequencer runs a terminal instruction (i.e., `CO_*` opcodes).
    */
   EventAwaitable upload(Sequencer&);

   /**
    * @brief Dumps the current internal state of the train into the terminal
    */
   void dump() const;

   /**
    * @brief Get the current segment `(start_pos, end_pos)` of the train.
    */
   std::pair<TrackIt, TrackIt> cur_segment() const;

   /**
    * @brief Get the next segment `(start_pos, end_pos)` of the train along the
    * route such that the total length is at least `dX`. Returns `std::nullopt`
    * if this is the last segment.
    */
   std::optional<std::pair<TrackIt, TrackIt>> next_segment(mm_t dX) const;

public: // Train event handlers here
   /**
    * @brief Called when the train triggers the next sensor.
    */
   void on_next_sensor_hit(tick_t when);

   /**
    * @brief Called when the sequencer executes one of the CO_* opcodes.
    */
   void on_coro_command(SequenceCommand::Op, CoFunc);

   /**
    * @brief Called when the user wants to upload their own sequence.
    */
   void on_user_new_sequence(tid_t caller, SerializedSequenceT, bool blocking);

   /**
    * @brief Called when the user wants to suggest a new train state
    */
   void on_user_train_control(rpc_wrapper::marklin::_::TrainControl);

   /**
    * @brief Called when value of `are_switches_managed()` changes
    */
   void on_switch_mode_change();

private: // Data structures here
   /**
    * @brief A position on the track written as a temporal corrdinate.
    */
   struct TemporalPos {
      SensorId sensor;
      tick_t delay;
   };

   /**
    * @brief Kinematic state of the train
    */
   struct KinematicState {
      /// @brief Measured velocity of the last sensor-sensor segment
      double average_last_velocity = 0.0;
      /// @brief Estimated arrival time of the next sensor
      tick_t estimated_next_arrival = 0_ticks;
      /// @brief Delta between the estimated arrival and actual arrival
      tick_t last_arrival_time_error = 0_ticks;
      /// @brief Last sensor that was hit
      TrackIt last_sensor{};
      /// @brief Time the last sensor was hit
      tick_t last_sensor_time = 0_ticks;
   };

   /**
    * @brief Mutable state of the train. This is the state that can be changed
    * on-demand and dynamically.
    */
   struct RouteInfo {
      /// @brief Current speed-level of the train
      int speed_level = -1;
      /// @brief Current route of the train starting from `k_state_.last_sensor`
      TrackIt cur_route{};
   };

private: // Train kinematic modelling here
   /**
    * @brief Given the train's speed `v0` at the time the train issues the
    * `speed = 0` command, returns the distance the train will continue to
    * move until it's real velocity is zero.
    */
   mm_t compute_stop_distance(double v0) const;

   /**
    * @brief Given a point and a (persumed) constant velocity of the train,
    * return the earliest point the train must issue `speed = 0` such that
    * the train stops before the `stop` point. See also `compute_stop_distance`.
    *
    * If the point cannot be normalized (expressed as sensor + positive offset),
    * or if the point is after `stop`, then `std::nullopt` is returned.
    */
   std::optional<NormPos> compute_stop_point(NormPos stop, double v0) const;

   /**
    * @brief See `compute_stop_point(NormPos, double)`.
    */
   std::optional<NormPos> compute_stop_point(TrackIt stop, double v0) const;

   /**
    * @brief Given a normalized position (sensor + positive offset), return a
    * temporal position (sensor + delay) assuming the train travels at a
    * constant velocity `v0`.
    */
   TemporalPos compute_seq_pos(NormPos, double v0) const;

private:
   // Register the task as running within the registry
   void internal_run_coro(TrainTask);
   // Clean up any dead or completed tasks
   void internal_gc_coro();

private: // Coroutines go here
   TrainTask coro_wait_for_sequence();
   TrainTask coro_run_user_sequence();
   TrainTask coro_move_one_segment();

private: // Train's current internal state
   const uint8_t id_;
   FILE* const marklin_;
   user::rpc::client sequencer_;
   bool is_sequencer_deferred_;
   KinematicState k_state_;
   RouteInfo cur_state_;
   struct {
      EventRegistry events{};
      std::vector<TrainTask> tasks{};
   } coro_state_;

private: // User's next requested states/commands are placed here
   std::optional<RouteInfo> next_req_state_;
   struct {
      bool present = false;
      bool blocking = false;
      Sequencer seq{};
      tid_t caller = tid_t::INVALID;
   } user_seq_;
};
