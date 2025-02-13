#include <user/rpc.h>

#include "interface.h"

static tid_t nameserver_tid;

tid_t get_nameserver() { return nameserver_tid; }

void main() {
   // 1. Create the nameserver
   nameserver_tid = user::thread::create(1, "bin/k3nameserver.elf");
   assert(nameserver_tid > 0, "Failed to create name server");

   // 2. Launch a client task
   {
      auto id = user::thread::create(1, "bin/k3client.elf");
      assert(id > 0, "Failed to create the client task");
   }

   // 3. Register all the listeners for the init server
   user::rpc::server server{};
   server.add_handler<get_nameserver>();
   while (true) server.listen_once();
}
