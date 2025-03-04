#include <cxx/linked_list.h>
#include <cxx/units.h>
#include <user/print.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "services/interface.h"

using namespace user;
constexpr int64_t TickLength = (int64_t)core::KernelTickInterval;

struct TasksToDelay : cxx::IntrusiveListNode<TasksToDelay> {
   tid_t id;
   uint64_t wakeup_time;
};

static bool initialized = false;
static uint64_t start_time_us = 0;
static uint64_t cur_time_us = 0;
static cxx::IntrusiveList<TasksToDelay> task_queue;

int Time() {
   if (!initialized) return -1;
   return (cur_time_us - start_time_us) / 10_ms;
}

int Delay(int ticks) {
   auto task = new TasksToDelay{
         .id = rpc::server().sender_tid(),
         .wakeup_time = cur_time_us + ticks * (uint64_t)TickLength,
   };
   task_queue.push_back(task);
   return 0;
}

int DelayUntil(int absolute_time) {
   auto task = new TasksToDelay{
         .id = rpc::server().sender_tid(),
         .wakeup_time = (uint64_t)(absolute_time * (uint64_t)TickLength),
   };
   task_queue.push_back(task);
   return 0;
}

int UpdateTime(int new_time) {
   if (!initialized) {
      start_time_us = new_time;
      initialized = true;
      for (auto task : task_queue) {
         task->wakeup_time += start_time_us;
      }
   }
   cur_time_us = new_time;

   // Check which threads to wake up
   auto it = task_queue.begin();
   while (it != task_queue.end() && !task_queue.empty()) {
      auto task = *it;
      ++it;
      if (task->wakeup_time <= cur_time_us) {
         auto status = rpc::defer_reply<int>(task->id, (int)cur_time_us);
         assert(status >= 0, "Wake up thread failed");
         task_queue.remove(task);
         delete task;
      }
   }
   return 0;
}

void main() {
   // Ask the init thread for the name server's ID, then register self
   auto id = rpc::client{thread::get_parent_tid()}.invoke<GetNameServerTid>();

   // Start the child thread
   auto clock_notifier_tid = thread::create(NotifierPriority, "bin/system/clocknotifyd");
   assert(clock_notifier_tid != tid_t::INVALID, "Failed to create clock notifier");

   // Add handlers for RPC server
   rpc::server().add_handler<Time>();
   rpc::server().add_handler<Delay>(true);
   rpc::server().add_handler<DelayUntil>(true);
   rpc::server().add_handler<UpdateTime>();

   // Listen for 1 update from the clock notifier, before making self visible
   rpc::server().listen_once();
   rpc::client{id}.invoke<RegisterAs>(TaskName{"clockd"});

   while (true) rpc::server().listen_once();
}
