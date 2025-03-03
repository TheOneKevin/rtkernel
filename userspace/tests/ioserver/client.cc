#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

rpc::client iodc{tid_t::INVALID};

static void my_puts(char const* str) {
   while (*str) iodc.invoke<Putc>(0, *str++);
}

static void my_gets() {
   int cpos = 0;
   while (true) {
      auto c = (char)iodc.invoke<Getc>(0);
      if (c == '\b' || c == 127) {
         if (cpos > 0) {
            my_puts("\b \033[D");
            cpos--;
         }
      } else if (c == '\r') {
         my_puts("\r\n> ");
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
   rpc::client nsc{ns};
   tid_t iod = nsc.invoke<WhoIs>(TaskName{"iod"});
   user::log("Found IO daemon at: %lld\r\n", iod);
   iodc.set_tid(iod);
   my_puts("Hello, World!\r\n");
   my_puts("We will now attempt to read from the console.\r\n> ");
   my_gets();
}