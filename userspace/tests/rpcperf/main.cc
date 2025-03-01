#include <cxx/string.h>
#include <user/rpc.h>

#include "platform/platform.h"
#include "user/thread.h"

//===----------------------------------------------------------------------===//

constexpr int N = 1024;

static inline uint64_t read_timer() {
   return (((uint64_t)platform::PeripheralMemoryMap.SysTimer.CHI.val()) << 32) |
          ((uint64_t)platform::PeripheralMemoryMap.SysTimer.CLO.val());
}

uint64_t reply(uint64_t data) { return data; }

void main() {
   auto pid = user::thread::get_parent_tid();
   if ((int64_t)pid < 0) {
      user::rpc::server server{};
      server.add_handler<reply>();
      auto id = user::thread::create(2, "bin/tests/rpcperf");
      assert(id != tid_t::INVALID);
      while (true) server.listen_once();
   } else {
      auto tid = user::thread::get_parent_tid();
      user::rpc::client client{tid};
      uint64_t average = 0;
      for (int i = 0; i < N; i++) {
         auto start = read_timer();
         client.invoke<reply>((uint64_t)0xDEADBEEF);
         auto elapsed = read_timer() - start;
         if (i > N / 2) average += elapsed;
      }
      user::print("Average Time = %lld us\r\n", average / (N / 2));
      user::thread::exit();
   }
}
