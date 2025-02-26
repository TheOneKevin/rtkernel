#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

static void puts(tid_t iod, char const* str) {
   while(*str) rpc::client{iod}.invoke<Putc>(0, *str++);
}

static void gets(tid_t iod) {
   while(true) {
      auto c = (char) rpc::client{iod}.invoke<Getc>(0);
      rpc::client{iod}.invoke<Putc>(0, c);
   }
}

void main() {
   auto ns = rpc::client{thread::get_parent_tid()}.invoke<GetNameServerTid>();
   tid_t iod = tid_t::INVALID;
   while (iod == tid_t::INVALID) {
      iod = rpc::client{ns}.invoke<WhoIs>(TaskName{"iod"});
   }
   user::log("Found IO daemon at: %lld\r\n", iod);
   puts(iod, "Hello, World!\r\n");
   puts(iod, "We will now attempt to read from the console.\r\n> ");
   gets(iod);
}