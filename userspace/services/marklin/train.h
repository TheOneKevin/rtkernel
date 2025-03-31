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
   using Segment = TrackGraph::Segment;
   using SequenceCommand = rpc_wrapper::marklin::_::SequenceCommand;
   using CoFunc = rpc_wrapper::marklin::_::SequenceCommand::CoFunc;
   using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;
   using Sequencer = rpc_wrapper::marklin::_::Sequencer;
   using NodeId = rpc_wrapper::marklin::NodeId;
   using TrainControl = rpc_wrapper::marklin::_::TrainControl;

public: // Constructors, destructors and operators here
   Train(uint8_t id, FILE* marklin, tid_t sequencer);

public: // Public API functions here
   /**
    * @brief
    */
   int on_location_changed(NodeId node);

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
   EventAwaitable upload(Sequencer& seq);

   /**
    * @brief Dumps the current internal state of the train into the terminal
    */
   void dump() const;

public: // Train event handlers here
   /**
    * @brief Called when the train triggers the next sensor.
    */
   void on_next_sensor_hit(tick_t when);

   /**
    * @brief Called when the sequencer executes one of the CO_* opcodes.
    */
   void on_coro_command(SequenceCommand::Op op, CoFunc fn_id);

   /**
    * @brief Called when the user wants to upload their own sequence.
    */
   void on_user_new_sequence(tid_t caller, SerializedSequenceT buf, bool blocking);

   /**
    * @brief Called when the user wants to suggest a new train state
    */
   void on_user_train_control(TrainControl ctl);

   /**
    * @brief Called when value of `are_switches_managed()` changes
    */
   void on_switch_mode_change();

private: // Data structures here
   /**
    * @brief A position on the track written as a temporal corrdinate.
    */
   struct TemporalPos {
      std::optional<SensorId> sensor;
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
      /// @brief Current terminal
      std::optional<TrackIt> terminal = std::nullopt;
   };

private: // Train kinematic modelling here
   /**
    * @brief Given the train's speed `v0` at the time the train issues the
    * `speed = 0` command, returns the distance the train will continue to
    * move until it's real velocity is zero.
    */
   mm_t compute_stop_distance(double v0) const;

   /**
    * @brief ...
    */
   NormPos compute_stop_point(TrackIt stop_from, double v0) const;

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
   TaskRegistry tasks_;
   TrackIt reservation_end_;

private: // User's next requested states/commands are placed here
   std::optional<RouteInfo> next_req_state_;
   struct {
      bool present = false;
      bool blocking = false;
      Sequencer seq{};
      tid_t caller = tid_t::INVALID;
   } user_seq_;
};
