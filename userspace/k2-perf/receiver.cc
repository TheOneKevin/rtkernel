#include <user/assert.h>
#include <user/print.h>
#include <user/rpc.h>
#include <user/thread.h>

#include "interface.h"

using namespace user;

void main() {
   tid_t init_tid = user::thread::get_parent_tid();
   auto params = rpc::client{init_tid}.invoke<GetTestParams>();

   tid_t tid;
   char msg[params.msg_size];
   char rep[params.msg_size];

   if (params.send_first) {
      user::thread::yield();
   }

   for (int i = 0; i < N; i++) {
      auto result1 = syscalls::Receive(&tid, msg, params.msg_size);
      assert(result1 >= 0, "Receive failed");
      auto result2 = syscalls::Reply(tid, rep, params.msg_size);
      assert(result2 >= 0, "Reply failed");
   }
}
