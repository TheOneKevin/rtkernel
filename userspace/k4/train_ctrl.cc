#include <cxx/hash_map.h>

#include "interface.h"

using namespace user;

static rpc::client io_server{tid_t::INVALID};
static cxx::HashMap<uint8_t, uint8_t> train_speeds;

int SetTrainSpeed(uint8_t train, uint8_t speed) {
   // Always turn on the light
   speed += 16;

   // Set the speed and save it
   io_server.invoke<Putc>(MARKLIN, (char)speed);
   io_server.invoke<Putc>(MARKLIN, (char)train);
   train_speeds.insert(train, speed);

   // Send go signal
   io_server.invoke<Putc>(MARKLIN, (char)96);

   return 0;
}

int ReverseTrain(uint8_t train) {
   // Set the train speed to 0 first (16 since light is on)
   io_server.invoke<Putc>(MARKLIN, (char)16);
   io_server.invoke<Putc>(MARKLIN, (char)train);

   // Reverse the train
   io_server.invoke<Putc>(MARKLIN, (char)15);
   io_server.invoke<Putc>(MARKLIN, (char)train);

   // Restore the original speed
   auto node = train_speeds.find(train);
   uint8_t speed = node ? node->value : 0;
   io_server.invoke<Putc>(MARKLIN, (char)speed);
   io_server.invoke<Putc>(MARKLIN, (char)train);

   // Send go signal
   io_server.invoke<Putc>(MARKLIN, (char)96);

   return 0;
}

int SetSwitch(uint8_t sw, char direction) {
   char dir = 33 ? (direction == 'S') : 34;

   io_server.invoke<Putc>(MARKLIN, dir);
   io_server.invoke<Putc>(MARKLIN, (char)sw);

   return 0;
}

int Stop() {
   io_server.invoke<Putc>(MARKLIN, (char)97);

   return 0;
}

void main() {
   rpc::server server;
   server.add_handler<SetTrainSpeed>();
   server.add_handler<ReverseTrain>();
   server.add_handler<SetSwitch>();
   server.add_handler<Stop>();

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};
   // name_server.invoke<RegisterAs>(TrainCtrlName);
   name_server.invoke<RegisterAs>(TaskName{"train_ctrl"});

   // Get IO server from the name server
   // tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   tid_t io_tid = name_server.invoke<WhoIs>(TaskName{"iod"});
   io_server.set_tid(io_tid);

   while (true) server.listen_once();
}
