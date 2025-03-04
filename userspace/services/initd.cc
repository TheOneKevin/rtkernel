#include <cxx/hash_map.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "services/interface.h"

static tid_t nameserver_tid = tid_t::INVALID;

tid_t GetNameServerTid() { return nameserver_tid; }

tid_t InitdSystemStart(InitOptions options) {
   // Init thread now is able to handle the get parameters request
   user::rpc::server().add_handler<GetNameServerTid>();

   // Create the name server
   nameserver_tid = user::thread::create(0, "bin/system/nsd");
   assert(nameserver_tid != tid_t::INVALID, "Failed to create nsd");

   if (options.clock_server) {
      // Create the clockd and wait for nsd registration
      tid_t clock_tid = user::thread::create(ServerPriority, "bin/system/clockd");
      assert(clock_tid != tid_t::INVALID, "Failed to create clockd");
      user::rpc::server().listen_once();
   }

   if (options.io_server) {
      // Create iod and wait for nsd registration
      tid_t io_tid = user::thread::create(ServerPriority, "bin/system/iod");
      assert(io_tid != tid_t::INVALID, "Failed to create iod");
      user::rpc::server().listen_once();
   }

   if (options.idle) {
      // Create the idle thread
      tid_t idle_tid = user::thread::create(IdlePriority, "bin/system/idled");
      assert(idle_tid != tid_t::INVALID, "Failed to create idle thread");
   }

   return nameserver_tid;
}
