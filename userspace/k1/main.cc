#include <user/print.h>
#include <user/thread.h>

// Smaller number means higher priority
// The first task, aka entry_thread, has priority 5
void main() {
   int tid = user::thread::my_tid();
   user::print("Entering the first task: %d\r\n", tid);

   int higher_priority = 3;
   int lower_priority = 7;

   int tid1 = user::thread::create(lower_priority, "bin/k1_print.elf");
   user::print("Created task %d with lower priority\r\n", tid1);
   int tid2 = user::thread::create(lower_priority, "bin/k1_print.elf");
   user::print("Created task %d with lower priority\r\n", tid2);

   int tid3 = user::thread::create(higher_priority, "bin/k1_print.elf");
   user::print("Created task %d with higher priority\r\n", tid3);
   int tid4 = user::thread::create(higher_priority, "bin/k1_print.elf");
   user::print("Created task %d with higher priority\r\n", tid4);

   user::print("Exiting the first task\r\n");
   user::thread::exit();
}
