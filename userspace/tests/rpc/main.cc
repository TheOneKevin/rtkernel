#include <cxx/string.h>
#include <string.h>
#include <user/assert.h>
#include <user/rpc.h>
#include <user/thread.h>

#include <memory>

#include "user/rpc.h"

using namespace user;

//===----------------------------------------------------------------------===//

constexpr int N = 1024;

std::shared_ptr<rpc::MessageStream> back_;
const char* const test_string = "Hello, World!";

void test_void() {
   // Test to see if void(void) is valid
   asm volatile("nop");
}

uint64_t test_echo(uint64_t arg) {
   // Does `arg` survive a round-trip?
   return arg;
}

auto test_mb_size(uint64_t size) {
   rpc::MessageBuffer<32> buf{back_};
   buf.resize(size);
   return buf;
}

void test_send_256(rpc::MessageBuffer<256> buf) {
   assert(buf.size() == strlen(test_string) + 1);
   assert(!strcmp((char *)buf.data(), test_string));
   user::print("Got size: %d\r\n", buf.size());
   user::print("Got data: %s\r\n", buf.data());
}

void main() {
   auto pid = thread::get_parent_tid();
   back_ = std::make_shared<rpc::MessageStream>(rpc::msg_size_t{0});
   back_->resize(256);
   if ((int64_t)pid < 0) {
      rpc::server().add_handler<test_void>();
      rpc::server().add_handler<test_echo>();
      rpc::server().add_handler<test_mb_size>();
      rpc::server().add_handler<test_send_256>();
      auto id = thread::create(2, "bin/tests/rpc");
      assert(id != tid_t::INVALID);
      while (true) rpc::server().listen_once();
   } else {
      auto tid = thread::get_parent_tid();
      rpc::client client{tid};
      print("void test_void(void): There should be no errors.\r\n");
      {
         client.invoke<test_void>();
      }
      print("Testing sending/receiving u64\r\n");
      {
         constexpr uint64_t payload = 0xDEADBEEF'CAFEBABE;
         auto res = client.invoke<test_echo>(payload);
         assert(res == payload);
      }
      print("Testing resizing the buffer\r\n");
      {
         auto buf = client.invoke<test_mb_size>(5);
         print("Got size: %lld\r\n", buf.size());
         assert(buf.size() == 5);
      }
      print("Testing send a MessageBuffer<256>\r\n");
      {
         rpc::MessageBuffer<256> buf{back_};
         buf.resize(strlen(test_string) + 1);
         strcpy((char *)buf.data(), test_string);
         client.invoke<test_send_256>(buf);
      }
      thread::exit();
   }
}
