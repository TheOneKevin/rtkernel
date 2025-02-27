#include <user/assert.h>

#include "services/interface.h"

using namespace user;

void main() {
   auto& server = initd_system_start(false);

   // Create the display task and wait for nsd registration
   tid_t display_tid = thread::create(3, "bin/k4/display");
   assert(display_tid != tid_t::INVALID, "Failed to create the display task");
   server.listen_once();

   // Create the time task and wait for nsd registration
   // tid_t time_tid = thread::create(4, "bin/k4/time");
   // assert(time_tid != tid_t::INVALID, "Failed to create the time task");
   // server.listen_once();

   // Create the console task and wait for nsd registration
   tid_t console_tid = thread::create(2, "bin/k4/console");
   assert(console_tid != tid_t::INVALID, "Failed to create the console task");
   server.listen_once();

   // Create the train_sensor task and wait for nsd registration
   // tid_t train_sensor_tid = thread::create(2, "bin/k4/train_sensor");
   // assert(train_sensor_tid != tid_t::INVALID, "Failed to create the train_sensor task");
   // server.listen_once();

   // Create the train_ctrl task and wait for nsd registration
   tid_t train_ctrl_tid = thread::create(2, "bin/k4/train_ctrl");
   assert(train_ctrl_tid != tid_t::INVALID, "Failed to create the train_ctrl task");
   server.listen_once();

   // Create the idle task and wait for nsd registration
   // tid_t idle_tid = thread::create(IdlePriority, "bin/k4/idle");
   // assert(idle_tid != tid_t::INVALID, "Failed to create the idle task");
   // server.listen_once();
}
