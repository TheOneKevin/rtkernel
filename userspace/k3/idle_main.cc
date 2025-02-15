#include <cxx/units.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"
#include "user/print.h"

using namespace user;

void main() {
   // Grab the name server from the ID
   auto params = rpc::client{thread::get_parent_tid()}.invoke<GetParameters>();
   auto clockserver_tid =
         rpc::client{params.nameserver_tid}.invoke<WhoIs>(TaskName{"clock_server"});
   assert(clockserver_tid >= 0, "Failed to find clock server");
   rpc::client clock_server{clockserver_tid};

   int64_t total_time = 0;
   int64_t busy_time = 0;

   while (true) {
      int start = clock_server.invoke<Time>(clockserver_tid);
      asm volatile("wfi");
      int delta = clock_server.invoke<Time>(clockserver_tid) - start;

      total_time += delta;
      busy_time += delta - 10_ms;

      const int64_t idle_time_num = total_time - busy_time;
      const int64_t percent = (idle_time_num * 1000 + total_time / 2) / total_time;
      print("Idle Time: %lld.%lld%%\r\n", percent / 10, percent % 10);
   }
}
