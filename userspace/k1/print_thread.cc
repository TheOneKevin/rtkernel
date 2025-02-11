#include <user/print.h>
#include <user/thread.h>

void main() {
   int my_tid = user::thread::my_tid();
   int my_parent_tid = user::thread::my_parent_tid();

   user::print("Entering Task %d, Parent %d\r\n", my_tid, my_parent_tid);
   user::thread::yield();

   user::print("Leaving Task %d, Parent %d\r\n", my_tid, my_parent_tid);
   user::thread::exit();
}
