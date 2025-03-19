#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"
#include "services/interface.h"

using namespace user;

void main() {
   // Get the parameters from initd
   tid_t init_tid = user::thread::get_parent_tid();
   auto params = user::rpc::client{init_tid}.invoke<GetParameters>();

   // Get the clock server from the name server
   rpc::client name_server{params.nameserver_tid};
   tid_t clock_tid = name_server.invoke<WhoIs>(ClockServerName);
   rpc::client clock_server{clock_tid};

   // Invoke the delay from the clock server
   for (int i = 1; i <= params.delay_times; i++) {
      clock_server.invoke<Delay>(params.delay_ticks);
      user::print("Client #%d TID=%lld Iteration %d/%d Delay=%d\r\n", params.idx,
                  user::thread::get_tid(), i, params.delay_times, params.delay_ticks);
   }
}
