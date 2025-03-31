#include <cxx/utility.h>
#include <string.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "user/print.h"
#include "user/services.h"
#include "user/thread.h"

#ifndef ENABLE_VAR_LOG
#include "platform/platform.h"
#endif

static FILE* varlog;

extern "C" {

//===----------------------------------------------------------------------===//
// Our own private ABI
//===----------------------------------------------------------------------===//

void __crt0_init_hook() {
   // Open the stdio device
   user::services::who_is(user::internal::stdio_file_path_.c_str());
   stdout = fopen(user::internal::stdio_file_path_.c_str(), "rw");
   stdin = stdout;
   stderr = stdout;
   varlog = fopen("/var/log", "rw");
   setvbuf(stdout, NULL, _IOLBF, 0);
   // setvbuf(stderr, NULL, _IONBF, 0);
   setvbuf(varlog, NULL, _IOLBF, 0);
   if (errno != 0) {
      exit(errno);
   }
}

void putchar_log_(char c) {
#ifdef ENABLE_VAR_LOG
   putc(c, varlog);
#else
   using namespace platform;
   while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
   PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(c);
#endif
}
}
