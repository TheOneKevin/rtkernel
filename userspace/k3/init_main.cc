#include <cxx/hash_map.h>
#include <user/rpc.h>

#include "interface.h"
#include "user/thread.h"

static tid_t nameserver_tid = -1;
static user::rpc::server server{};
static cxx::HashMap<tid_t, ClientParams> client_params{};

ClientParams GetParameters() {
   auto sender = server.sender_tid();
   auto params = client_params.find(sender);
   if (params)
      return params->value;
   else
      return ClientParams{
            .i = -1,
            .nameserver_tid = nameserver_tid,
            .delay_ticks = -1,
            .delay_times = -1,
      };
}

void main() {
   // Init thread now is able to handle the get parameters request
   server.add_handler<GetParameters>();

   // Create the name server
   nameserver_tid = user::thread::create(1, "bin/k3nameserver.elf");
   assert(nameserver_tid > 0, "Failed to create name server");

   // Create the clock server and listen for the response
   tid_t clockserver_tid = user::thread::create(2, "bin/k3clockserver.elf");
   assert(clockserver_tid > 0, "Failed to create clock server");
   server.listen_once();

   // Launch Client 1
   auto id1 = user::thread::create(3, "bin/k3client.elf");
   assert(id1 >= 0, "Failed to create the client task");
   client_params.insert(id1, ClientParams{
                                   .i = 1,
                                   .nameserver_tid = nameserver_tid,
                                   .delay_ticks = 10,
                                   .delay_times = 20,
                             });
   server.listen_once();

   // Launch Client 2
   auto id2 = user::thread::create(4, "bin/k3client.elf");
   assert(id2 >= 0, "Failed to create the client task");
   client_params.insert(id2, ClientParams{
                                   .i = 2,
                                   .nameserver_tid = nameserver_tid,
                                   .delay_ticks = 23,
                                   .delay_times = 9,
                             });
   server.listen_once();

   // Launch Client 3
   auto id3 = user::thread::create(5, "bin/k3client.elf");
   assert(id3 >= 0, "Failed to create the client task");
   client_params.insert(id3, ClientParams{
                                   .i = 3,
                                   .nameserver_tid = nameserver_tid,
                                   .delay_ticks = 33,
                                   .delay_times = 6,
                             });
   server.listen_once();

   // Launch Client 4
   auto id4 = user::thread::create(6, "bin/k3client.elf");
   assert(id4 >= 0, "Failed to create the client task");
   client_params.insert(id4, ClientParams{
                                   .i = 4,
                                   .nameserver_tid = nameserver_tid,
                                   .delay_ticks = 71,
                                   .delay_times = 3,
                             });
   server.listen_once();

   // Create idle thread
   tid_t idle_tid = user::thread::create(10, "bin/k3idle.elf");
   assert(idle_tid > 0, "Failed to create idle thread");
   server.listen_once();
}
