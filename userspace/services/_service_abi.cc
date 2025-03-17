#include <cstdio>
#include <cstring>

#include "platform/platform.h"

constexpr size_t PrintBufferSize = 256;
static char stream_buffer[PrintBufferSize]{};
static char* out_buf_ptr = &stream_buffer[0];

extern "C" void __crt0_init_hook() {
   stdin = nullptr;
   stdout = nullptr;
   stderr = nullptr;
}

static void flush_log_() {
   using namespace platform;
   const auto n = out_buf_ptr - stream_buffer;
   *out_buf_ptr = 0;
   out_buf_ptr = stream_buffer;
   for (unsigned i = 0; i < n && stream_buffer[i]; i++) {
#ifdef ENABLE_UART3_DEBUG
      while (PeripheralMemoryMap.UART3.FR->tx_fifo_full);
      PeripheralMemoryMap.UART3.DR->data = static_cast<uint8_t>(stream_buffer[i]);
#else
      while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
      PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(stream_buffer[i]);
#endif
   }
}

extern "C" void putchar_log_(char c) {
   *out_buf_ptr++ = c;
   const auto n = out_buf_ptr - stream_buffer;
   if (c == '\n' || c == '\r' || n >= PrintBufferSize) {
      flush_log_();
   }
}

extern "C" void _fprintf_adapter(char c, void* fp) {
   putchar_log_(c);
}
