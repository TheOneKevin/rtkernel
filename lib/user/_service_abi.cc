#include <stdlib.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

static FILE* varlog;

extern "C" void __crt0_init_hook() {
   stdin = nullptr;
   stdout = nullptr;
   stderr = nullptr;
   varlog = fopen("/var/log", "rw");
   setvbuf(varlog, NULL, _IOLBF, 0);
   if (errno != 0) {
      exit(errno);
   }
}

extern "C" void putchar_log_(char c) { putc(c, varlog); }
extern "C" void _fprintf_adapter(char c, void* fp) { putchar_log_(c); }
