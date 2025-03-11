#include <user/print.h>
#include <user/services.h>

#include "marklind.h"

using namespace marklin;

static FILE* MARKLIN = nullptr;

void marklin::cmd::init() {
   // FIXME(kevin): should not using who_is to ensure the service exists
   user::services::who_is("/dev/ttyS3");
   MARKLIN = fopen("/dev/ttyS3", "rw");
}

void marklin::cmd::set_train_speed(uint8_t train, uint8_t speed) {
   user::log("SetTrainSpeed(%d, %d)\r\n", train, speed);
   // Always turn on the light
   speed += 16;

   // Set the speed
   std::putc(speed, MARKLIN);
   std::putc(train, MARKLIN);

   // Send go signal
   std::putc(96, MARKLIN);
   std::fflush(MARKLIN);

   // Update train data
   monitor::update_train_speed(train, speed);
}

void marklin::cmd::set_switch(uint8_t sw, char direction) {
   char dir = (direction == 'S') ? 33 : 34;

   // Change the switch direction
   std::putc(dir, MARKLIN);
   std::putc(sw, MARKLIN);

   // Turn off the solenoid
   std::putc(32, MARKLIN);
   std::fflush(MARKLIN);

   // Update the track
   track::update_switch(sw, (direction == 'S'));
}

void marklin::cmd::reverse_train(uint8_t train) {
   std::putc(15, MARKLIN);
   std::putc(train, MARKLIN);
   std::fflush(MARKLIN);
}

void marklin::cmd::stop_all() {
   std::putc(97, MARKLIN);
   std::fflush(MARKLIN);
}
