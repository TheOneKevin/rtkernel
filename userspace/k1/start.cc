#include "libkernel/stdio.h"
#include <user/thread.h>

extern "C" void test_task();

// smaller number means higher priority
// The first task, aka userspace_entry, has priority 5
extern "C" [[noreturn]] void userspace_entry() {
   libkernel::out("First user task: entering\r\n");
   auto tid = user::thread::my_tid();
   libkernel::out("First task: %lld\r\n", tid);

   auto higher_priority = 3;
   auto lower_priority = 7;

   auto tid1 = user::thread::create(lower_priority, test_task);
   libkernel::out("Created task with lower priority: %lld\r\n", tid1);
   auto tid2 = user::thread::create(lower_priority, test_task);
   libkernel::out("Created task with lower priority: %lld\r\n", tid2);

   auto tid3 = user::thread::create(higher_priority, test_task);
   libkernel::out("Created task with higher priority: %lld\r\n", tid3);
   auto tid4 = user::thread::create(higher_priority, test_task);
   libkernel::out("Created task with higher priority: %lld\r\n", tid4);

   libkernel::out("First user task: exiting\r\n");
   user::thread::exit();

   __builtin_unreachable();
} 

extern "C" void test_task() {
   auto my_tid = user::thread::my_tid();
   auto my_parent_tid = user::thread::my_parent_tid();

   libkernel::out("Entering Task %lld, Parent %lld\r\n", my_tid, my_parent_tid);
   user::thread::yield();

   libkernel::out("Leaving Task %lld, Parent %lld\r\n", my_tid, my_parent_tid);
   user::thread::exit();
}
