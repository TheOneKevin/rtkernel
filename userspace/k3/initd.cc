#include <cxx/hash_map.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"
#include "services/interface.h"

static tid_t nameserver_tid = tid_t::INVALID;
static cxx::HashMap<int64_t, ClientParams> client_params;

ClientParams GetParameters() {
   tid_t sender = user::rpc::server().sender_tid();
   auto params = client_params.find((int64_t)sender);

   if (params) {
      return params->value;
   } else {
      return ClientParams{
            .idx = -1,
            .nameserver_tid = nameserver_tid,
            .delay_ticks = -1,
            .delay_times = -1,
      };
   }
}

void main() {
   nameserver_tid = InitdSystemStart({.clock_server = true, .io_server = false, .idle = false,});

   // Init thread now is able to handle the get parameters request
   user::rpc::server().add_handler<GetParameters>();

   // Create task 1 and wait for nsd registration
   auto id1 = user::thread::create(3, "bin/k3/task");
   assert(id1 != tid_t::INVALID, "Failed to create task 1");
   client_params.insert(
         (int64_t)id1,
         ClientParams{
               .idx = 1, .nameserver_tid = nameserver_tid, .delay_ticks = 10, .delay_times = 20});
   user::rpc::server().listen_once();

   // Create task 2 and wait for nsd registration
   auto id2 = user::thread::create(4, "bin/k3/task");
   assert(id2 != tid_t::INVALID, "Failed to create task 2");
   client_params.insert(
         (int64_t)id2,
         ClientParams{
               .idx = 2, .nameserver_tid = nameserver_tid, .delay_ticks = 23, .delay_times = 9});
   user::rpc::server().listen_once();

   // Create task 3 and wait for nsd registration
   auto id3 = user::thread::create(5, "bin/k3/task");
   assert(id3 != tid_t::INVALID, "Failed to create task 3");
   client_params.insert(
         (int64_t)id3,
         ClientParams{
               .idx = 3, .nameserver_tid = nameserver_tid, .delay_ticks = 33, .delay_times = 6});
   user::rpc::server().listen_once();

   // Create task 4 and wait for nsd registration
   auto id4 = user::thread::create(6, "bin/k3/task");
   assert(id4 != tid_t::INVALID, "Failed to create task 4");
   client_params.insert(
         (int64_t)id4,
         ClientParams{
               .idx = 4, .nameserver_tid = nameserver_tid, .delay_ticks = 71, .delay_times = 3});
   user::rpc::server().listen_once();

   // Create idle task and wait for nsd registration
   tid_t idle_tid = user::thread::create(10, "bin/k3/idle");
   assert(idle_tid != tid_t::INVALID, "Failed to create idle thread");
}
