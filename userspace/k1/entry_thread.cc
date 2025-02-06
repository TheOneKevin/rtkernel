#include <user/thread.h>

#include "libkernel/print.h"

void print_thread();

// Smaller number means higher priority
// The first task, aka entry_thread, has priority 5
extern "C" [[noreturn]] void entry_thread() {
   libkernel::out("First user task: entering\r\n");
   auto tid = user::thread::my_tid();
   libkernel::out("First task: %lld\r\n", tid);

   auto higher_priority = 3;
   auto lower_priority = 7;

   auto tid1 = user::thread::create(lower_priority, print_thread);
   libkernel::out("Created task with lower priority: %lld\r\n", tid1);
   auto tid2 = user::thread::create(lower_priority, print_thread);
   libkernel::out("Created task with lower priority: %lld\r\n", tid2);

   auto tid3 = user::thread::create(higher_priority, print_thread);
   libkernel::out("Created task with higher priority: %lld\r\n", tid3);
   auto tid4 = user::thread::create(higher_priority, print_thread);
   libkernel::out("Created task with higher priority: %lld\r\n", tid4);

   libkernel::out("First user task: exiting\r\n");
   user::thread::exit();
}
