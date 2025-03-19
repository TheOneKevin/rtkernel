#include "train.h"

#include <cassert>
#include <optional>
#include <stdexcept>

#include "marklin.h"

using SequenceType = rpc_wrapper::marklin::_::SequenceCommand::Type;

/**
 * @brief Returns true if `lhs` is subset of `rhs`
 */
static bool is_sequence_type_subset(SequenceType lhs, SequenceType rhs) {
   if (rhs == SequenceType::ANY_SEQUENCE) return true;
   return rhs == lhs;
}

void Train::set_train_speed(unsigned speed) {
   // Check arguments
   if (speed > 14 || speed < 0) {
      throw std::invalid_argument{"speed level must be within [0, 14]"};
   }
   // Send the train speed command
   std::putc(speed & 0xFF, marklin_);
   std::putc(state_.id, marklin_);
   std::fflush(marklin_);
   // Update the current speed
   state_.speed_level = speed;
}

void Train::upload_sequence(SequenceType type, SerializedSequenceT seq) {
   if (!next_seq_type_.has_value()) return;
   if (!is_sequence_type_subset(type, next_seq_type_.value())) return;
   next_seq_type_ = std::nullopt;
   user::rpc::defer_reply<seq::GetNewSequence>(sequencer_.get_tid(), seq);
}

void Train::get_new_sequence(SequenceType type) {
   assert(next_seq_type_ == std::nullopt);
   next_seq_type_ = type;
   switch (type) {
      case SequenceType::STOP_SEQUENCE:
         get_stop_sequence();
         break;
   }
}
