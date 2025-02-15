#include <cxx/units.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"

using namespace user;

void main() {
   // Grab the name server from the ID
   auto params = rpc::client{thread::get_parent_tid()}.invoke<GetParameters>();
   auto cs_tid = rpc::client{params.nameserver_tid}.invoke<WhoIs>(TaskName{"clock_server"});
   assert(cs_tid >= 0, "Failed to find clock server");
   rpc::client clock_server{cs_tid};

   int total_time = 0;
   int busy_time = 0;

   for (;;) {
      auto start = clock_server.invoke<Time>(0);
      asm volatile("wfi");
      auto delta = clock_server.invoke<Time>(0) - start;
      total_time += delta;
      busy_time += delta - 10_ms;
      print("Idle Time: %d/%d", total_time - busy_time, total_time);
   }
}
