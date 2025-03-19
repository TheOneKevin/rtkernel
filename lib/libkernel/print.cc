#include "libkernel/print.h"

#include <cxx/format.h>
#include <cxx/source_location.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <stdint.h>

#include "platform/platform.h"

namespace libkernel {
   LL kernel_log_mask;
}

//===----------------------------------------------------------------------===//
// UART functions

static void console_emit(char c) {
   using namespace platform;
#ifdef ENABLE_UART3_DEBUG
   while (PeripheralMemoryMap.UART3.FR->tx_fifo_full);
   PeripheralMemoryMap.UART3.DR->data = static_cast<uint8_t>(c);
#else
   while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
   PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(c);
#endif
}

//===----------------------------------------------------------------------===//
// Helper functions

constexpr int PrintBufferSize = 512;
static char stream_buffers[2][PrintBufferSize];
static char* stream_buffer_ptrs[] = {&stream_buffers[0][0], &stream_buffers[1][0]};

template <int i>
   requires(i == 0 || i == 1)
static void stream(char c, char**) {
   auto& ptr = stream_buffer_ptrs[i];
   auto& buf = stream_buffers[i];
   *ptr++ = c;
   if (c == '\n' || (ptr - buf) >= PrintBufferSize) {
      *ptr = 0;
      ptr = buf;
      for (unsigned j = 0; j < PrintBufferSize && buf[j]; j++) console_emit(buf[j]);
   }
}

// FIXME(kevin): Implement fflush(), then run it when platform::halt() is called.

static void stream_err(char c, char**) { console_emit(c); }

constexpr void print_fn_name(std::source_location const& loc) {
   enum class State { BEGIN, FOUND_SPACE, END };
   auto name = loc.function_name();
   char buf[cxx::strlen(name) + 1];
   State state = State::BEGIN;
   int j = 0;
   for (auto i = 0U; i < cxx::strlen(name); i++) {
      auto ch = name[i];
      if (state == State::BEGIN && ch == ' ')
         state = State::FOUND_SPACE;
      else if (state == State::FOUND_SPACE) {
         if (ch == '&' || ch == '*')
            continue;
         else if (ch == '(' || ch == '[')
            state = State::END;
         else
            buf[j++] = name[i];
      }
   }
   buf[j] = 0;
   cxx::format<stream<1>>(nullptr, "\e[38;5;39m\e[1m%s\e[0m: ", buf);
}

//===----------------------------------------------------------------------===//
// C++ wrapper functions

int libkernel::out(const char* format, ...) {
   va_list args;
   va_start(args, format);
   int ret = -1;
   ret = cxx::vformat<stream<0>>(nullptr, format, args);
   va_end(args);
   return ret;
}

int libkernel::err(const char* format, ...) {
   va_list args;
   va_start(args, format);
   int ret = -1;
   ret = cxx::vformat<stream_err>(nullptr, format, args);
   va_end(args);
   return ret;
}

int libkernel::_log_internal(LL ty, std::source_location const& loc, const char* format, ...) {
   uint64_t time = platform::PeripheralMemoryMap.SysTimer.CHI.val();
   time <<= 32;
   time |= platform::PeripheralMemoryMap.SysTimer.CLO.val();
   uint64_t seconds = us_t{time} / 1_s;
   uint64_t ms = us_t{time} / 100_ms;
   cxx::format<stream<1>>(nullptr, "\e[38;5;247m[%08lld.%03lld] ", seconds, ms);
   print_fn_name(loc);
   if (ty == LL::ERROR) cxx::format<stream<1>>(nullptr, "\e[31m");
   va_list args;
   va_start(args, format);
   int ret = -1;
   ret = cxx::vformat<stream<1>>(nullptr, format, args);
   va_end(args);
   if (ty == LL::ERROR) cxx::format<stream<1>>(nullptr, "\e[0m");
   return ret;
}
