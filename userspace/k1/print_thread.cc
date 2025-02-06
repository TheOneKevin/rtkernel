#include <user/thread.h>

#include "libkernel/print.h"

[[noreturn]] void print_thread() {
   auto my_tid = user::thread::my_tid();
   auto my_parent_tid = user::thread::my_parent_tid();

   libkernel::out("Entering Task %lld, Parent %lld\r\n", my_tid, my_parent_tid);
   user::thread::yield();

   libkernel::out("Leaving Task %lld, Parent %lld\r\n", my_tid, my_parent_tid);
   user::thread::exit();
}
