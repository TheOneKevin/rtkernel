#include <cctype>
#include <cstdio>

static void my_gets() {
   int cpos = 0;
   while (true) {
      auto c = std::getc(stdin);
      if (c == '\b' || c == 127) {
         if (cpos > 0) {
            std::printf("\b \033[D");
            std::fflush(stdout);
            cpos--;
         }
      } else if (c == '\r') {
         std::printf("\r\n> ");
         std::fflush(stdout);
         cpos = 0;
      } else if(std::isprint(c)) {
         if (cpos < 80) {
            std::putchar(c);
            std::fflush(stdout);
            cpos++;
         }
      }
   }
}

void main() {
   std::printf("Hello, World!\r\n");
   std::printf("We will now attempt to read from the console.\r\n> ");
   std::fflush(stdout);
   my_gets();
}