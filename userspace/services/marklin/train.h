#pragma once

#include <user/generator.h>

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

public: // Constructors, destructors and operators here
   Train(uint8_t id, FILE* marklin, tid_t sequencer);

public: // Public API functions here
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
    * @brief Dumps the current internal state of the train into the terminal
    */
   void dump() const;

public: // Train event handlers here
   /**
    * @brief
    */
   int on_location_changed(NodeId);

   /**
    * @brief Called when the train triggers the next sensor.
    */
   void on_next_sensor_hit(tick_t when, uint8_t);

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
   int on_user_train_control(rpc_wrapper::marklin::_::TrainControl);

   /**
    * @brief Called when value of `are_switches_managed()` changes
    */
   void on_switch_mode_change();

   /**
    * @brief Called when the train missed a sensor.
    */
   void on_sensor_miss(SensorId, uint8_t);

private: // Data structures here
   /**
    * @brief Kinematic state of the train
    */
   struct KinematicState {
      /// @brief Current speed-level of the train
      int speed_level = 0;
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
      /// @brief Last estimate of stop distance
      mm_t last_stop_dist_estimate{0};
   };

   struct ReservationInfo {
      bool success;
      Segment seg;
   };

   struct StopInfo {
      std::optional<SensorId> sensor;
      tick_t delay;
   };

   /**
    * @brief Mutable state of the train. This is the state that can be changed
    * on-demand and dynamically.
    */
   struct RouteInfo {
      /// @brief The target speed-level of the train
      int target_speed_level = 0;
      /// @brief Current route of the train starting from `k_state_.last_sensor`
      TrackIt cur_route{};
      /// @brief Current terminal
      std::optional<NormPos> terminal = std::nullopt;
      /// @brief Populated iff the train has a request to stop (i.e., terminal)
      std::optional<StopInfo> stop = std::nullopt;

      void reset() {
         stop = std::nullopt;
         terminal = std::nullopt;
         target_speed_level = 0;
      }
   };

private: // Train private helper fnctions here
   /// @brief Coroutine call to upload a sequence. Will block the caller task
   /// until sequencer yields control back.
   EventAwaitable upload(Sequencer&);

   /// @brief Given the train's speed `v0` at the time the train issues the
   /// `speed = 0` command, returns the train's stop distance.
   mm_t compute_stop_distance(double v0) const;

   /// @brief Returns a point at least dX distance from the end of the segment.
   /// Returns the start of segment if dX > length of segment.
   std::optional<NormPos> compute_stop_point(Segment, mm_t dX) const;

   /// @brief Internal event triggered when the train exits the current sub-segment.
   void on_next_sub_segment();

   double get_alpha_estimate(double v0) const;
   double get_speed_estimate() const;
   bool try_route_from_stopped(TrackIt dest_it, bool reverse_only = false);

   // If the stopping segment contains merge, we have to make sure its state
   // allows fn -> st because we may reverse at this segment
   void process_stop_sw(Segment seg);

private: // Coroutines (`coro_`) and helpers (`coh_`) go here
   TrainTask coro_wait_for_sequence();
   TrainTask coro_run_user_sequence();
   TrainTask coro_move_one_segment();
   TrainTask coro_resume_sequence();
   TrainTask coro_stop_sequence();
   cxx::generator<ReservationInfo> coh_reserve_next(double, mm_t);
   EventAwaitable coh_resume_sequence(TrackIt old_end);
   EventAwaitable coh_stop_sequence(StopInfo, CoFunc);

private: // Train's current internal state
   const uint8_t id_;
   FILE* const marklin_;
   user::rpc::client sequencer_;
   bool is_sequencer_deferred_;
   KinematicState k_state_;
   RouteInfo cur_state_;
   TaskRegistry tasks_;
   Segment cur_segment_;
   Sequencer seq_{};
   /// @brief True if overwrite the states in coh_reserve_next
   bool overwrite = false;
   /// @brief True if the train hit the stop sensor after routing
   bool hit_stop_sensor = false;

private: // User's next requested states/commands are placed here
   struct {
      bool present = false;
      bool blocking = false;
      Sequencer seq{};
      tid_t caller = tid_t::INVALID;
   } user_seq_;
};
