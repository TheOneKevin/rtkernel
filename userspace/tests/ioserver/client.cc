#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

rpc::client iodc{tid_t::INVALID};

static void puts(char const* str) {
   while (*str) iodc.invoke<Putc>(0, *str++);
}

static void gets() {
   int cpos = 0;
   while (true) {
      auto c = (char)iodc.invoke<Getc>(0);
      if (c == '\b' || c == 127) {
         if (cpos > 0) {
            puts("\b \033[D");
            cpos--;
         }
      } else if (c == '\r') {
         puts("\r\n> ");
         cpos = 0;
      } else {
         if (cpos < 80) {
            iodc.invoke<Putc>(0, c);
            cpos++;
         }
      }
   }
}

void main() {
   auto ns = rpc::client{thread::get_parent_tid()}.invoke<GetNameServerTid>();
   tid_t iod = tid_t::INVALID;
   rpc::client nsc{ns};
   while (iod == tid_t::INVALID) {
      iod = nsc.invoke<WhoIs>(TaskName{"iod"});
   }
   user::log("Found IO daemon at: %lld\r\n", iod);
   iodc.set_tid(iod);
   puts("Hello, World!\r\n");
   puts("We will now attempt to read from the console.\r\n> ");
   gets();
}