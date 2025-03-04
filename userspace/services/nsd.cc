#include <user/rpc.h>

#include <unordered_map>
#include <vector>

#include "services/interface.h"

using namespace user;

struct ServiceInfo {
   tid_t service_id;
   std::vector<tid_t> blocked_tasks;

   ServiceInfo(tid_t id = tid_t::INVALID) : service_id{id}, blocked_tasks{} {}
};

static std::unordered_map<std::string, ServiceInfo> name_to_tid{};

int RegisterAs(TaskName name) {
   std::string str_name{name.name};
   auto task = name_to_tid.find(str_name);
   const auto svc_id = rpc::server().sender_tid();
   if (task != name_to_tid.end()) {
      auto& val = task->second;
      // 1. Task already exists. Error out.
      if (val.service_id != tid_t::INVALID) {
         return -1;
      }
      // 2. Task DNE but the node was created by WhoIs(). We unblock all the
      //    callees and give them our ID.
      val.service_id = svc_id;
      while (!val.blocked_tasks.empty()) {
         auto id = val.blocked_tasks.back();
         val.blocked_tasks.pop_back();
         rpc::defer_reply<tid_t>(id, (tid_t)svc_id);
      }
   } else {
      // 3. Task DNE in the hash map at all. Create it.
      name_to_tid[str_name] = ServiceInfo(svc_id);
   }
   user::log("Nameserver registered %s = %ld\r\n", name.name, rpc::server().sender_tid());
   return 0;
}

tid_t WhoIs(TaskName name) {
   // 1. If there isn't a task registered, create a node
   std::string str_name{name.name};
   if (name_to_tid.find(str_name) == name_to_tid.end()) {
      name_to_tid[str_name] = ServiceInfo{};
   }
   // 2. If the task is newly created/DNE, then block the caller.
   //    Otherwise, return the found task immediately.
   auto& task = name_to_tid[str_name];
   if (task.service_id == tid_t::INVALID) {
      task.blocked_tasks.push_back(rpc::server().sender_tid());
   } else {
      rpc::defer_reply<tid_t>(rpc::server().sender_tid(), (tid_t)task.service_id);
   }
   return tid_t::INVALID;
}

void main() {
   rpc::server().add_handler<RegisterAs>();
   rpc::server().add_handler<WhoIs>(true);
   while (true) rpc::server().listen_once();
}
