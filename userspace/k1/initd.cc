#include <user/print.h>
#include <user/thread.h>

// Assume the priority of the initd task is 1
void main() {
   tid_t init_tid = user::thread::get_tid();
   user::print("Entering the init task: %d\r\n", init_tid);

   int higher_priority = 0;
   int lower_priority = 3;

   tid_t tid1 = user::thread::create(lower_priority, "bin/k1/task");
   user::print("Created task %d with lower priority\r\n", tid1);
   tid_t tid2 = user::thread::create(lower_priority, "bin/k1/task");
   user::print("Created task %d with lower priority\r\n", tid2);

   tid_t tid3 = user::thread::create(higher_priority, "bin/k1/task");
   user::print("Created task %d with higher priority\r\n", tid3);
   tid_t tid4 = user::thread::create(higher_priority, "bin/k1/task");
   user::print("Created task %d with higher priority\r\n", tid4);

   user::print("Exiting the init task\r\n");
   user::thread::exit();
}
