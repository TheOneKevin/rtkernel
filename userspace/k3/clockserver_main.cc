#include <cxx/linked_list.h>
#include <cxx/units.h>
#include <user/print.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"

using namespace user;

struct TasksToDelay : cxx::IntrusiveListNode<TasksToDelay> {
   tid_t id;
   uint64_t wakeup_time;
};

static rpc::server server{};
static bool initialized = false;
static uint64_t start_time_us = 0;
static uint64_t cur_time_us = 0;
static cxx::IntrusiveList<TasksToDelay> task_queue;

int Time(tid_t) {
   if (!initialized) return -1;
   return cur_time_us - start_time_us;
}

int Delay(tid_t, int ticks) {
   auto task = new TasksToDelay{
         .id = server.sender_tid(),
         .wakeup_time = cur_time_us + ticks * (uint64_t)TickLength,
   };
   task_queue.push_back(task);
   return 0;
}

int DelayUntil(tid_t, int absolute_time) {
   auto task = new TasksToDelay{
         .id = server.sender_tid(),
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
   auto params = rpc::client{thread::get_parent_tid()}.invoke<GetParameters>();
   rpc::client{params.nameserver_tid}.invoke<RegisterAs>(TaskName{"clock_server"});

   tid_t clock_notifier_tid = thread::create(1, "bin/k3clocknotifier.elf");
   assert(clock_notifier_tid > 0, "Failed to create clock notifier");

   // Add handlers for RPC server
   server.add_handler<Time>();
   server.add_handler<Delay>(true);
   server.add_handler<DelayUntil>(true);
   server.add_handler<UpdateTime>();
   while (true) server.listen_once();
}
