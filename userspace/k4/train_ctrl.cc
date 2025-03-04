#include <unordered_map>

#include "interface.h"

using namespace user;

static rpc::client clock_server{tid_t::INVALID};
static rpc::client io_server{tid_t::INVALID};
static std::unordered_map<uint8_t, uint8_t> train_speeds;

int SetTrainSpeed(uint8_t train, uint8_t speed) {
   // Always turn on the light
   speed += 16;

   // Set the speed and save it
   io_server.invoke<Putc>(MARKLIN, (char)speed);
   io_server.invoke<Putc>(MARKLIN, (char)train);
   train_speeds[train] = speed;

   // Send go signal
   io_server.invoke<Putc>(MARKLIN, (char)96);

   return 0;
}

int ReverseTrain(uint8_t train) {
   // Set the train speed to 0 first (16 since light is on)
   io_server.invoke<Putc>(MARKLIN, (char)16);
   io_server.invoke<Putc>(MARKLIN, (char)train);
   clock_server.invoke<Delay>(300);

   // Reverse the train
   io_server.invoke<Putc>(MARKLIN, (char)15);
   io_server.invoke<Putc>(MARKLIN, (char)train);

   // Restore the original speed
   auto node = train_speeds.find(train);
   uint8_t speed = (node == train_speeds.end()) ? 0 : node->second;
   io_server.invoke<Putc>(MARKLIN, (char)speed);
   io_server.invoke<Putc>(MARKLIN, (char)train);

   // Send go signal
   io_server.invoke<Putc>(MARKLIN, (char)96);

   return 0;
}

int SetSwitch(uint8_t sw, char direction) {
   char dir = (direction == 'S') ? 33 : 34;

   // change the switch direction
   io_server.invoke<Putc>(MARKLIN, dir);
   io_server.invoke<Putc>(MARKLIN, (char)sw);

   // turn off the solenoid
   io_server.invoke<Putc>(MARKLIN, (char)32);

   return 0;
}

int Stop() {
   io_server.invoke<Putc>(MARKLIN, (char)97);

   return 0;
}

void main() {
   rpc::server().add_handler<SetTrainSpeed>();
   rpc::server().add_handler<ReverseTrain>();
   rpc::server().add_handler<SetSwitch>();
   rpc::server().add_handler<Stop>();

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};
   name_server.invoke<RegisterAs>(TrainCtrlName);

   // Get clock server from the name server
   tid_t clock_tid = name_server.invoke<WhoIs>(ClockServerName);
   clock_server.set_tid(clock_tid);

   // Get IO server from the name server
   tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   io_server.set_tid(io_tid);

   while (true) rpc::server().listen_once();
}
