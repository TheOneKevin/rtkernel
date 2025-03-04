#include <user/print.h>
#include <user/thread.h>

void main() {
   tid_t my_tid = user::thread::get_tid();
   tid_t my_parent_tid = user::thread::get_parent_tid();

   user::print("Entering Task %d, Parent %d\r\n", my_tid, my_parent_tid);
   user::thread::yield();

   user::print("Leaving Task %d, Parent %d\r\n", my_tid, my_parent_tid);
   user::thread::exit();
}
