#include <user/rpc.h>

#include "cxx/__internal/cstring.h"
#include "services/interface.h"

using namespace user;

static const char* const welcome_text =
      "  __  __            _    _ _        _____ _   _ \r\n"
      " |  \\/  |          | |  | (_)      / ____| | | |\r\n"
      " | \\  / | __ _ _ __| | _| |_ _ __ | |    | |_| |\r\n"
      " | |\\/| |/ _` | '__| |/ / | | '_ \\| |    | __| |\r\n"
      " | |  | | (_| | |  |   <| | | | | | |____| |_| |\r\n"
      " |_|  |_|\\__,_|_|  |_|\\_\\_|_|_| |_|\\_____|\\__|_|\r\n";

rpc::client iodc{tid_t::INVALID};

static void _print_fn(char c, char**) { iodc.invoke<Putc>(0, c); }

static int my_printf(const char* fmt, ...) {
   va_list args;
   va_start(args, fmt);
   int ret = -1;
   ret = cxx::vformat<_print_fn>(nullptr, fmt, args);
   va_end(args);
   return ret;
}

static void gets(char* out, size_t limit) {
   my_printf("> ");
   size_t cpos = 0;
   while (true) {
      auto c = static_cast<char>(iodc.invoke<Getc>(0));
      if (c == '\b' || c == 127) {
         if (cpos > 0) {
            my_printf("\b \033[D");
            out[--cpos] = 0;
         }
      } else if (c == '\r' || c == '\n') {
         out[cpos] = 0;
         return;
      } else if(cxx::isprint(c)) {
         if (cpos < limit) {
            iodc.invoke<Putc>(0, c);
            out[cpos++] = c;
         }
      }
   }
}

static bool parse_byte(char const* str, uint8_t* out) {
   extern int errno;
   char* p;
   *out = (uint8_t)cxx::strtol(str, &p, 16);
   if (errno != 0) {
      errno = 0;
      return false;
   }
   return true;
}

template <typename T>
struct smart_ptr {
   smart_ptr(size_t N) { ptr_ = new T[N]; }
   ~smart_ptr() { delete[] ptr_; }
   T* operator()() { return ptr_; }

private:
   T* ptr_;
};

static bool parse_command(char* pch) {
   if (pch[1] != ' ' && pch[1] != 0) {
      return false;
   }
   char cmd = pch[0];
   pch = cxx::strtok(pch, " ");
   switch (cmd) {
      // Command format: w N byte byte byte ...
      case 'w': {
         // 1. Parse the "N" parameter
         pch = cxx::strtok(nullptr, " ");
         int N = cxx::atoi(pch);
         if (N <= 0) return false;
         // 2. Allocate a buffer and parse the bytes
         smart_ptr<uint8_t> tx_buf(N);
         int i;
         for (i = 0; i < N; i++) {
            pch = cxx::strtok(nullptr, " ");
            if (pch == nullptr || !parse_byte(pch, &tx_buf()[i])) return false;
         }
         if (i != N) return false;
         // 3. Now we have a valid write command, write it to the output
         my_printf("Writing %d bytes to UART3:\r\n", N);
         for (int i = 0; i < N; i++) {
            iodc.invoke<Putc>(3, (char)tx_buf()[i]);
            my_printf("%02x ", tx_buf()[i]);
         }
         my_printf("\r\n");
         return true;
      }
      // Command format: r N
      case 'r': {
         // 1. Parse the "N" parameter
         pch = cxx::strtok(nullptr, " ");
         int N = cxx::atoi(pch);
         my_printf("Waiting for %d bytes of input, timeout in 1 second.\r\n", N);
         // 2. Grab the characters one at a time
         for (int i = 0; i < N; i++) {
            int rc = iodc.invoke<GetcTimeout>(3, (int)10_ms);
            if (rc < 0) {
               my_printf("Byte %d timeout\r\n", i);
            } else {
               my_printf("Byte %d = %02x\r\n", i, rc);
            }
         }
         return true;
      }
      case '?': {
         my_printf(
               "Help:\r\n"
               "\tw N args...  Write N bytes to UART3. `args...` must be space-separated hex.\r\n"
               "\tr N          Read N bytes from UART3. The timeout will be 10 ms.\r\n"
               "\t?            Displays this message.\r\n");
         return true;
      }
      default:
         return false;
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

   my_printf("\r\n%s\r\nType ? for help message.\r\n", welcome_text);
   auto buffer = new char[80];
   while (true) {
      gets(buffer, 80);
      my_printf("\r\n");
      if (!parse_command(buffer)) {
         my_printf("Invalid command.\r\n");
      }
   }
   delete[] buffer;
}
