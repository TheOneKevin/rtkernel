#include <stdlib.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

#ifndef ENABLE_VAR_LOG
#include "platform/platform.h"
#endif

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

extern "C" void putchar_log_(char c) {
#ifdef ENABLE_VAR_LOG
   putc(c, varlog);
#else
   using namespace platform;
   while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
   PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(c);
#endif
}

extern "C" void _fprintf_adapter(char c, void* fp) { putchar_log_(c); }
