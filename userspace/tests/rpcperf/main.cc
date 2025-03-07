#include <cxx/string.h>
#include <user/assert.h>
#include <user/rpc.h>
#include <user/thread.h>

#include <memory>

#include "platform/platform.h"
#include "user/rpc.h"

using namespace user;

//===----------------------------------------------------------------------===//

constexpr int N = 1024;

std::shared_ptr<rpc::MessageStream> back_;

static inline uint64_t read_timer() {
   return (((uint64_t)platform::PeripheralMemoryMap.SysTimer.CHI.val()) << 32) |
          ((uint64_t)platform::PeripheralMemoryMap.SysTimer.CLO.val());
}

void reply0() {
   // Test to see if void(void) is valid
   asm volatile("nop");
}

uint64_t reply16(uint64_t data) { //
   return data;
}

auto reply64(uint64_t) { //
   return rpc::MessageBuffer<64>{back_};
}

auto reply128(uint64_t) { //
   return rpc::MessageBuffer<128>{back_};
}

auto reply256(uint64_t) { //
   return rpc::MessageBuffer<256>{back_};
}

auto reply_size(uint64_t size) {
   rpc::MessageBuffer<32> buf{back_};
   buf.resize(size);
   return buf;
}

void reply_error(uint64_t) {
   // This also tests if void(not void) is valid
   throw std::exception{};
}

void send256(rpc::MessageBuffer<256> buf) { (void)buf; }

template <auto Fn, typename ArgTy>
void measure(rpc::client& client, ArgTy&& arg0) {
   uint64_t average1 = 0, average2 = 0;
   constexpr int Samples = N / 2;

   for (int i = 0; i < N; i++) {
      uint64_t start, elapsed1, elapsed2;
      {
         start = read_timer();
         try {
            client.invoke<Fn>(std::forward<ArgTy>(arg0));
            elapsed1 = read_timer() - start;
         } catch (std::exception&) {
            elapsed1 = read_timer() - start;
         }
      }
      elapsed2 = read_timer() - start;
      if (i > N - Samples) {
         average1 += elapsed1;
         average2 += elapsed2;
      }
   }
   print("Average1 Time = %lld us\r\n", average1 / Samples);
   print("Average2 Time = %lld us\r\n", average2 / Samples);
}

void main() {
   auto pid = thread::get_parent_tid();
   back_ = std::make_shared<rpc::MessageStream>(rpc::msg_size_t{0});
   back_->resize(256);
   if ((int64_t)pid < 0) {
      rpc::server().add_handler<reply0>();
      rpc::server().add_handler<reply16>();
      rpc::server().add_handler<reply64>();
      rpc::server().add_handler<reply128>();
      rpc::server().add_handler<reply256>();
      rpc::server().add_handler<reply_size>();
      rpc::server().add_handler<reply_error>();
      rpc::server().add_handler<send256>();
      auto id = thread::create(2, "bin/tests/rpcperf");
      assert(id != tid_t::INVALID);
      while (true) rpc::server().listen_once();
   } else {
      auto tid = thread::get_parent_tid();
      rpc::client client{tid};
      print("Test calling void(void). There should be no errors.\r\n");
      client.invoke<reply0>();
      print("Send 16b Receive 16b\r\n");
      measure<reply16>(client, (uint64_t)0xDEADBEEF);
      print("Send 16b Receive 64b\r\n");
      measure<reply64>(client, 0);
      print("Send 16b Receive 128b\r\n");
      measure<reply128>(client, 0);
      print("Send 16b Receive 256b\r\n");
      measure<reply256>(client, 0);
      print("Send 16b Receive error\r\n");
      measure<reply_error>(client, 0);
      print("Testing resizing the buffer\r\n");
      {
         auto buf = client.invoke<reply_size>(5);
         print("Got size: %lld\r\n", buf.size());
         assert(buf.size() == 5);
      }
      print("Testing send a MessageBuffer<256>\r\n");
      {
         client.invoke<send256>(rpc::MessageBuffer<256>{back_});
      }
      thread::exit();
   }
}
