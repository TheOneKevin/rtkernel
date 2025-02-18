#include <user/thread.h>

#include "interface.h"
#include "user/rpc.h"

void main() {
   auto init_task = user::thread::get_parent_tid();
   auto params = user::rpc::client{init_task}.invoke<GetParameters>();

   // 1. Grab the nameserver and find the clock server
   user::rpc::client name_server{params.nameserver_tid};
   tid_t clock_server_tid = -1;
   while (clock_server_tid < 0) {
      clock_server_tid = name_server.invoke<WhoIs>(TaskName{"clock_server"});
   }
   user::rpc::client cs{clock_server_tid};

   // 2. Invoke the delay from the clock server
   for (int i = 1; i <= params.delay_times; i++) {
      cs.invoke<Delay>(clock_server_tid, params.delay_ticks);
      user::print("Client #%d TID=%lld Iteration %d/%d Delay=%d\r\n", params.i,
                  user::thread::get_tid(), i, params.delay_times, params.delay_ticks);
   }
}
