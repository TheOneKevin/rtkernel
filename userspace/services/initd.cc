#include <cxx/hash_map.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "services/interface.h"

static tid_t nameserver_tid = tid_t::INVALID;
static user::rpc::server server{};

tid_t GetNameServerTid() { return nameserver_tid; }

user::rpc::server& initd_system_start(bool create_idle) {
   // Init thread now is able to handle the get parameters request
   server.add_handler<GetNameServerTid>();

   // Create the name server
   nameserver_tid = user::thread::create(0, "bin/system/nsd");
   assert(nameserver_tid != tid_t::INVALID, "Failed to create nsd");

   // Create the clockd and wait for nsd registration
   tid_t clock_tid = user::thread::create(ServerPriority, "bin/system/clockd");
   assert(clock_tid != tid_t::INVALID, "Failed to create clockd");
   server.listen_once();

   // Create iod and wait for nsd registration
   tid_t io_tid = user::thread::create(ServerPriority, "bin/system/iod");
   assert(io_tid != tid_t::INVALID, "Failed to create iod");
   server.listen_once();

   // Create the idle thread
   if (create_idle) {
      tid_t idle_tid = user::thread::create(IdlePriority, "bin/system/idle");
      assert(idle_tid != tid_t::INVALID, "Failed to create idle thread");
   }

   // Hand off to the wrapper init task
   return server;
}
