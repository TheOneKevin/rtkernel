#include <cxx/hash_map.h>
#include <user/rpc.h>

#include "interface.h"

static tid_t nameserver_tid;
static cxx::HashMap<tid_t, ClientParams> client_params{};
static user::rpc::server server{};

ClientParams get_parameters() {
   auto sender = server.sender_tid();
   return client_params.find(sender)->value;
}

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
   server.add_handler<get_parameters>();
   for (int i = 0; i < 4; i++) server.listen_once();
}
