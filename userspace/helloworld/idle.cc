#include <user/print.h>
#include <user/rpc.h>
#include <user/thread.h>

int idle_task_ready() {
   user::print("Idle task is ready\r\n");
   return 0;
}

int main() {
   user::print("Enter idle thread\r\n");
   user::rpc::server server;
   server.add_handler<idle_task_ready>();
   server.listen_once();

   // Test for interrupt
   uint64_t count = 0;
   while (true) {
      if (count % 500000 == 0) {
         user::print("i");
      }
      count++;
   }
}
