#include <user/rpc.h>
#include <user/thread.h>

#include <cassert>
#include <string>
#include <vector>

#include "rpc_wrapper/interface.h"

using namespace user;
using rpc_wrapper::ns::Task;

//===----------------------------------------------------------------------===//
// Name resolution handlers
//===----------------------------------------------------------------------===//

struct ServiceInfo {
   /// @brief Underlying service (id, channel)
   Task service;
   /// @brief The tasks waiting for the service to exist
   std::vector<tid_t> blocked_tasks;

   ServiceInfo(Task service = Task{}) : service{service}, blocked_tasks{} {}
};

static std::unordered_map<std::string, ServiceInfo> name_to_tid{};

int rpc_wrapper::ns::RegisterAs(TaskName name, int channel) {
   std::string str_name{name.name};
   // Error checking
   if(channel < 0 || str_name.empty()) {
      return -1;
   }
   // See if we can find the service & build a service structure
   auto entry = name_to_tid.find(str_name);
   Task service {
      .id = rpc::server().sender_tid(),
      .channel = channel
   };
   if (entry != name_to_tid.end()) {
      auto& val = entry->second;
      // 1. Task already exists. Error out.
      if (val.service.valid()) {
         return -1;
      }
      // 2. Task DNE but the node was created by WhoIs(). We unblock all the
      //    callees and give them our ID.
      val.service = service;
      while (!val.blocked_tasks.empty()) {
         auto id = val.blocked_tasks.back();
         val.blocked_tasks.pop_back();
         rpc::defer_reply<WhoIs>(id, service);
      }
   } else {
      // 3. Task DNE in the hash map at all. Create it.
      name_to_tid[str_name] = ServiceInfo(service);
   }
   user::log("Nameserver registered %s = %ld\r\n", name.name, rpc::server().sender_tid());
   return 0;
}

static void Defer_WhoIs(TaskName name) {
   // 1. If there isn't a task registered, create a node
   std::string str_name{name.name};
   auto it = name_to_tid.find(str_name);
   if (it == name_to_tid.end()) {
      name_to_tid[str_name] = ServiceInfo{};
   }
   // 2. If the task is newly created/DNE, then block the caller.
   //    Otherwise, return the found task immediately.
   auto& task = name_to_tid[str_name];
   if (!task.service.valid()) {
      task.blocked_tasks.push_back(rpc::server().sender_tid());
   } else {
      rpc::defer_reply<rpc_wrapper::ns::WhoIs>(rpc::server().sender_tid(), task.service);
   }
}

Task rpc_wrapper::ns::TryGetName(TaskName name) {
   auto task = name_to_tid.find(name.name);
   if (task != name_to_tid.end()) {
      return task->second.service;
   }
   return Task{};
}

//===----------------------------------------------------------------------===//
// I/O Service Initialization
//===----------------------------------------------------------------------===//

using IoConfig = rpc_wrapper::io::_::Config;

static std::unordered_map<tid_t, IoConfig> io_configs{};

IoConfig rpc_wrapper::io::_::GetConfig() {
   // Return the config that we stored for this service
   return io_configs[rpc::server().sender_tid()];
}

static void spawn_io_servers() {
   rpc::server().add_handler<rpc_wrapper::io::_::GetConfig>();
   tid_t id = thread::create(ServerPriority, "bin/system/iod");
   io_configs[id] = IoConfig{
         .type = IoConfig::Type::Master,
         .channel = 0,
         .master_prio = 1,
         .rx_prio = 0,
         .tx_prio = 3,
         .ttl_prio = 3,
         .has_ttl = 0,
   };
   id = thread::create(ServerPriority, "bin/system/iod");
   io_configs[id] = IoConfig{
         .type = IoConfig::Type::Master,
         .channel = 3,
         .master_prio = 1,
         .rx_prio = 0,
         .tx_prio = 3,
         .ttl_prio = 3,
         .has_ttl = 1,
   };
}

//===----------------------------------------------------------------------===//
// InitdSystemStart()
//===----------------------------------------------------------------------===//

void InitdSystemStart() {
   using namespace rpc_wrapper::ns;
   rpc::server().add_handler<RegisterAs>();
   rpc::server().add_handler<TryGetName>();
   rpc::server().add_deferred<WhoIs, Defer_WhoIs>();
   {
      spawn_io_servers();
   }
   {
      thread::args args{};
      args.putarg("3");
      thread::create(ServerPriority, "bin/system/clockd", args);
   }
   {
      thread::args args{};
      args.putarg("3");
      thread::create(ServerPriority, "bin/system/ptyd", args);
   }
   {
      thread::args args{};
      args.putarg("3");
      thread::create(ServerPriority, "bin/system/marklind", args);
   }
   thread::create(IdlePriority, "bin/system/idle");
}

//===----------------------------------------------------------------------===//
// Main
//===----------------------------------------------------------------------===//

#ifdef INITD_MAIN

void main() {
   InitdSystemStart();
   thread::create(10, "bin/tc1");
   while (true) rpc::server().listen_once();
}

#endif
