#include <cxx/hash_map.h>
#include <cxx/linked_list.h>
#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

struct TidContainer : cxx::IntrusiveListNode<TidContainer> {
   tid_t id;
   TidContainer(tid_t id) : id{id} {}
};

struct ServiceInfo {
   tid_t service_id;
   cxx::IntrusiveList<TidContainer>* blocked_tasks;

   ServiceInfo(tid_t id = tid_t::INVALID) {
      service_id = id;
      blocked_tasks = new cxx::IntrusiveList<TidContainer>();
   }
};

static cxx::HashMap<const char*, ServiceInfo, 32> name_to_tid{};

int RegisterAs(TaskName name) {
   auto task = name_to_tid.find(name.name);
   const auto svc_id = rpc::server().sender_tid();
   if (task) {
      // 1. Task already exists. Error out.
      if (task->value.service_id != tid_t::INVALID) {
         return -1;
      }
      // 2. Task DNE but the node was created by WhoIs(). We unblock all the
      //    callees and give them our ID.
      task->value.service_id = svc_id;
      while (!task->value.blocked_tasks->empty()) {
         auto blockee = task->value.blocked_tasks->pop_back();
         auto id = blockee->id;
         delete blockee;
         rpc::defer_reply<tid_t>(id, (tid_t)svc_id);
      }
   } else {
      // 3. Task DNE in the hash map at all. Create it.
      name_to_tid.insert(name.name, ServiceInfo(svc_id));
   }
   user::log("Nameserver registered %s = %ld\r\n", name.name, rpc::server().sender_tid());
   return 0;
}

tid_t WhoIs(TaskName name) {
   // 1. If there isn't a task registered, create a node
   auto task = name_to_tid.find(name.name);
   if (!task) {
      task = name_to_tid.insert(name.name, ServiceInfo{});
   }
   // 2. If the task is newly created/DNE, then block the caller.
   //    Otherwise, return the found task immediately.
   if (task->value.service_id == tid_t::INVALID) {
      task->value.blocked_tasks->push_back(new TidContainer(rpc::server().sender_tid()));
   } else {
      rpc::defer_reply<tid_t>(rpc::server().sender_tid(), (tid_t)task->value.service_id);
   }
   return tid_t::INVALID;
}

void main() {
   rpc::server().add_handler<RegisterAs>();
   rpc::server().add_handler<WhoIs>(true);
   while (true) rpc::server().listen_once();
}
