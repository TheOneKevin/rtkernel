#include <cxx/units.h>
#include <user/services.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "stdio.h"

static const char* const welcome_text =
      "  __  __            _    _ _        _____ _   _ \r\n"
      " |  \\/  |          | |  | (_)      / ____| | | |\r\n"
      " | \\  / | __ _ _ __| | _| |_ _ __ | |    | |_| |\r\n"
      " | |\\/| |/ _` | '__| |/ / | | '_ \\| |    | __| |\r\n"
      " | |  | | (_| | |  |   <| | | | | | |____| |_| |\r\n"
      " |_|  |_|\\__,_|_|  |_|\\_\\_|_|_| |_|\\_____|\\__|_|\r\n";

static FILE* marklin;

static void my_gets(char* out, size_t limit) {
   std::printf("> ");
   std::fflush(stdout);
   size_t cpos = 0;
   while (true) {
      auto c = std::getc(stdin);
      if (c == '\b' || c == 127) {
         if (cpos > 0) {
            std::printf("\b \033[D");
            std::fflush(stdout);
            out[--cpos] = 0;
         }
      } else if (c == '\r' || c == '\n') {
         out[cpos] = 0;
         return;
      } else if (std::isprint(c)) {
         if (cpos < limit) {
            std::putc(c, stdout);
            std::fflush(stdout);
            out[cpos++] = c;
         }
      }
   }
}

static bool parse_byte(char const* str, uint8_t* out) {
   extern int errno;
   char* p;
   *out = (uint8_t)std::strtol(str, &p, 16);
   if (errno != 0) {
      errno = 0;
      return false;
   }
   return true;
}

static bool parse_command(char* pch) {
   if (pch[1] != ' ' && pch[1] != 0) {
      return false;
   }
   char cmd = pch[0];
   pch = std::strtok(pch, " ");
   switch (cmd) {
      // Command format: w N byte byte byte ...
      case 'w': {
         // 1. Parse the "N" parameter
         pch = std::strtok(nullptr, " ");
         int N = std::atoi(pch);
         if (N <= 0) return false;
         // 2. Allocate a buffer and parse the bytes
         std::unique_ptr<uint8_t[]> tx_buf{new uint8_t[N]};
         int i;
         for (i = 0; i < N; i++) {
            pch = std::strtok(nullptr, " ");
            if (pch == nullptr || !parse_byte(pch, &tx_buf[i])) return false;
         }
         if (i != N) return false;
         // 3. Now we have a valid write command, write it to the output
         std::printf("Writing %d bytes to UART3:\r\n", N);
         for (int i = 0; i < N; i++) {
            putc((char)tx_buf[i], marklin);
            fflush(marklin);
            std::printf("%02x ", tx_buf[i]);
         }
         std::printf("\r\n");
         return true;
      }
      // Command format: r N
      case 'r': {
         // 1. Parse the "N" parameter
         pch = std::strtok(nullptr, " ");
         int N = std::atoi(pch);
         std::printf("Waiting for %d bytes of input, timeout in 1 second.\r\n", N);
         // 2. Grab the characters one at a time
         for (int i = 0; i < N; i++) {
            int rc = user::services::getc(marklin, 1_s);
            if (rc < 0) {
               std::printf("Byte %d timeout\r\n", i);
            } else {
               std::printf("Byte %d = %02x\r\n", i, rc);
            }
         }
         return true;
      }
      case 'q': {
         user::thread::exit();
         break;
      }
      case '?': {
         std::printf(
               "Help:\r\n"
               "\tw N args...  Write N bytes to UART3. `args...` must be space-separated hex.\r\n"
               "\tr N          Read N bytes from UART3. The timeout will be 10 ms.\r\n"
               "\tq            Exits the program.\r\n"
               "\t?            Displays this message.\r\n");
         return true;
      }
      default:
         return false;
   }
}

void main() {
   std::printf("\r\n%s\r\nType ? for help message.\r\n", welcome_text);
   user::services::who_is("/dev/ttyS3");
   marklin = fopen("/dev/ttyS3", "rw");
   auto buffer = new char[80];
   while (true) {
      my_gets(buffer, 80);
      std::printf("\r\n");
      if (!parse_command(buffer)) {
         std::printf("Invalid command.\r\n");
      }
   }
   delete[] buffer;
}
