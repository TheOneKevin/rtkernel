#include <user/assert.h>
#include <user/print.h>
#include <user/rpc.h>

#include <unordered_map>

#include "interface.h"

static std::unordered_map<tid_t, TestParams> client_params;

TestParams GetTestParams() {
   tid_t sender_tid = user::rpc::server().sender_tid();
   auto params = client_params.find(sender_tid);

   if (params != client_params.end()) {
      return params->second;
   } else {
      return TestParams{
            .msg_size = -1,
            .send_first = false,
            .receiver_tid = tid_t::INVALID,
            .test_id = -1,
      };
   }
}

int NotifyTestDone(int test_id) {
   user::print("Test #%d done\r\n", test_id);
   return 0;
}

static void run_test(int test_id, int msg_size, bool send_first) {
   auto sender_tid = user::thread::create(2, "bin/k2-perf/sender");
   assert(sender_tid != tid_t::INVALID, "Failed to create sender thread");
   auto receiver_tid = user::thread::create(2, "bin/k2-perf/receiver");
   assert(receiver_tid != tid_t::INVALID, "Failed to create receiver thread");

   // For both sender and receiver query
   client_params[sender_tid] = TestParams{msg_size, send_first, receiver_tid, test_id};
   client_params[receiver_tid] = TestParams{msg_size, send_first, receiver_tid, test_id};

   user::print("Running Test: Sender = %d, Receiver = %d, MsgSize = %d, SendFirst = %s\r\n",
               sender_tid, receiver_tid, msg_size, send_first ? "Yes" : "No");

   // Listen for both sender and receiver to get the test params
   user::rpc::server().listen_once();
   user::rpc::server().listen_once();

   // Listen for test done
   user::rpc::server().listen_once();
}

void main() {
   user::rpc::server().add_handler<GetTestParams>();
   user::rpc::server().add_handler<NotifyTestDone>();

   run_test(1, 4, true);
   run_test(2, 4, false);
   run_test(3, 64, true);
   run_test(4, 64, false);
   run_test(5, 256, true);
   run_test(6, 256, false);
}
