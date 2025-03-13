#include <user/assert.h>
#include <user/thread.h>

#include "services/interface.h"

void main() {
   InitdSystemStart({false, false, false});

   // Create the RPS server and wait for nsd registration
   tid_t server_tid = user::thread::create(2, "bin/k2-rps/server");
   assert(server_tid != tid_t::INVALID, "Failed to create the RPS server");
   user::rpc::server().listen_once();

   // Create RPS clients and wait for nsd registration
   // Client 2 and 3 play a game first for 3 rounds
   // Then Client 2 exits, Client 1 & 3 plays a new game for 2 rounds
   tid_t client1_tid = user::thread::create(5, "bin/k2-rps/client1");
   assert(client1_tid != tid_t::INVALID, "Failed to create RPS Client 1");
   user::rpc::server().listen_once();

   tid_t client2_tid = user::thread::create(4, "bin/k2-rps/client2");
   assert(client2_tid != tid_t::INVALID, "Failed to create RPS Client 2");
   user::rpc::server().listen_once();

   tid_t client3_tid = user::thread::create(4, "bin/k2-rps/client3");
   assert(client3_tid != tid_t::INVALID, "Failed to create RPS Client 3");
   user::rpc::server().listen_once();
}
