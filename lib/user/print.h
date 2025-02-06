#include <cxx/format.h>

#include "platform/platform.h"

namespace user {
   namespace internal {
      constexpr int PrintBufferSize = 512;

      static void stdout_(char c, char**) {
         using namespace platform;
         extern char stream_buffer[PrintBufferSize];
         extern char* out_buf_ptr;
         *out_buf_ptr++ = c;
         if (c == '\n' || (out_buf_ptr - stream_buffer) > PrintBufferSize) {
            *out_buf_ptr = 0;
            out_buf_ptr = stream_buffer;
            while ((*out_buf_ptr) && ((out_buf_ptr - stream_buffer) < PrintBufferSize)) {
               while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
               PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(c);
            }
            out_buf_ptr = stream_buffer;
         }
      }
   } // namespace internal

   [[maybe_unused]] static int print(const char* fmt, ...) {
      va_list args;
      va_start(args, fmt);
      int ret = -1;
      ret = cxx::vformat<internal::stdout_>(nullptr, fmt, args);
      va_end(args);
      return ret;
   }

} // namespace user