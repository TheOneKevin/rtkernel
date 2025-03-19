#include <user/assert.h>
#include <user/print.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"

using namespace user;

void main() {
   tid_t init_tid = user::thread::get_parent_tid();
   rpc::client init_task{init_tid};
   auto params = init_task.invoke<GetTestParams>();

   char msg[params.msg_size];
   char rep[params.msg_size];

   if (!params.send_first) {
      user::thread::yield();
   }

   uint64_t average = 0;
   for (int i = 0; i < N; i++) {
      auto start = read_timer();
      auto result = syscalls::Send(params.receiver_tid, msg, params.msg_size, rep, params.msg_size);
      assert(result >= 0, "Send failed");
      auto elapsed = read_timer() - start;
      if (i > N / 2) average += elapsed;
   }

   print("Average Time = %lld us\r\n", average / (N / 2));
   init_task.invoke<NotifyTestDone>(params.test_id);
}
