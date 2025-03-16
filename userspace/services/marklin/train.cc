#include "train.h"
#include <stdexcept>

void Train::set_train_speed(unsigned speed) {
   // Check arguments
   if(speed > 14 || speed < 0) {
      throw std::invalid_argument{"speed level must be within [0, 14]"};
   }
   // Send the train speed command
   std::putc(state_.id, marklin_);
   std::putc(speed & 0xFF, marklin_);
   std::fflush(marklin_);
   // Update the current speed
   state_.speed_level = speed;
}

void Train::notify_sequence(SequenceType type, SerializedSequenceT seq) {

}

void Train::wait_for_sequence(SequenceType type) {

}
