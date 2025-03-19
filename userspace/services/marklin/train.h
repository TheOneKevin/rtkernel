#pragma once

#include <optional>

#include "rpc_wrapper/marklin.h"
#include "track_graph.h"

class Train {
   using SequenceType = rpc_wrapper::marklin::_::SequenceCommand::Type;
   using SerializedSequenceT = rpc_wrapper::marklin::_::SerializedSequenceT;

public:
   /**
    * @brief Properties of the train travelling
    */
   struct State {
      uint8_t id;
      int speed_level;
      int estimated_velocity;
      int estimated_position;
      TrackGraph::iterator route;
   };

public:
   Train() : sequencer_{tid_t::INVALID} {}
   Train(int id, FILE* marklin, tid_t sequencer)
         : marklin_{marklin}, state_{}, sequencer_{sequencer}, next_seq_type_{std::nullopt} {
      state_.id = id;
      set_train_speed(0);
   }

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

private:
   /// @brief A position on the track the sequencer can understand
   struct SeqPos {
      SensorId sensor;
      tick_t delay;
   };

private:
   void get_stop_sequence();
   void get_try_reserve_sequence();

private:
   FILE* marklin_;
   State state_;
   /// @brief The sequencer client associated with this train
   user::rpc::client sequencer_;
   /// @brief If occupied, the type of sequence the sequencer is waiting for
   std::optional<SequenceType> next_seq_type_;
};
