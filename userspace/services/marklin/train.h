#pragma once

#include "rpc_wrapper/marklin.h"
#include "track_graph.h"

class Train {
   using SequenceType = rpc_wrapper::marklin::_::SequenceCommand::SequenceType;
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
         : sequencer_{sequencer}, marklin_{marklin}, state_{} {
      state_.id = id;
      state_.speed_level = 0;
   }
   void set_train_speed(unsigned speed);
   void notify_sequence(SequenceType, SerializedSequenceT);
   void wait_for_sequence(SequenceType);

private:
   user::rpc::client sequencer_;
   FILE* marklin_;
   State state_;
};
