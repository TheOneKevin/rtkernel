#include <cxx/linked_list.h>
#include <cxx/units.h>
#include <user/rpc.h>
#include <user/services.h>
#include <user/thread.h>

#include <cassert>
#include <charconv>
#include <stdexcept>

#include "core/constants.h"
#include "rpc_wrapper/interface.h"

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

int rpc_wrapper::clock::Time() {
   if (!initialized) return -1;
   return (cur_time_us - start_time_us) / core::KernelTickInterval;
}

void Deferred_Delay(int ticks) {
   auto task = new TasksToDelay{
         .id = rpc::server().sender_tid(),
         .wakeup_time = cur_time_us + ticks * (uint64_t)TickLength,
   };
   task_queue.push_back(task);
}

void Deferred_DelayUntil(int absolute_time) {
   auto task = new TasksToDelay{
         .id = rpc::server().sender_tid(),
         .wakeup_time = (uint64_t)(absolute_time * (uint64_t)TickLength),
   };
   task_queue.push_back(task);
}

int rpc_wrapper::clock::UpdateTime(int new_time) {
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
         auto status = rpc::defer_reply_unsafe<int>(task->id, (int)cur_time_us);
         assert(status >= 0 && "Wake up thread failed");
         task_queue.remove(task);
         delete task;
      }
   }
   return 0;
}

void server_main(int prio) {
   using namespace rpc_wrapper::ns;
   using namespace rpc_wrapper::clock;
   // The server is started with 1 argument, the priority of the child.
   // The child is started with no arguments.
   thread::create(prio, thread::current_name());
   // Add handlers for RPC server
   rpc::server().add_handler<Time>();
   rpc::server().add_deferred<Delay, Deferred_Delay>();
   rpc::server().add_deferred<DelayUntil, Deferred_DelayUntil>();
   rpc::server().add_handler<UpdateTime>();
   services::register_as("/dev/rtc");
   while (true) rpc::server().listen_once();
}

void notifier_main() {
   auto clockserver_tid = user::thread::get_parent_tid();
   rpc::client client{clockserver_tid};
   while (true) {
      auto new_time = user::syscalls::AwaitEvent(Event::UPDATE_TIME);
      client.invoke<rpc_wrapper::clock::UpdateTime>((int)new_time);
   }
}

void main() {
   if(thread::argc() == 1) {
      // Zero arguments means we are the notifier
      notifier_main();
   } else if(thread::argc() == 2) {
      // One argument means we are the server, and the notifier priority
      // is the argument
      int prio = NotifierPriority;
      auto arg1 = thread::argv(1);
      auto result = std::from_chars(arg1.data(), arg1.data() + arg1.size(), prio);
      if(result.ec == std::errc::invalid_argument) {
         throw std::invalid_argument{"clockd expects 1st argument to be an integer"};
      }
      server_main(prio);
   }
   throw std::invalid_argument{"clockd expects 0 or 1 arguments"};
}
