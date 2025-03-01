#pragma once

#include <cxx/format.h>
#include <user/thread.h>

#include "platform/platform.h"

namespace user {
   namespace internal {
      constexpr int PrintBufferSize = 512;
      static void stdout_(char c, char**) {
         using namespace platform;
         extern char stream_buffer[PrintBufferSize];
         extern char* out_buf_ptr;
         *out_buf_ptr++ = c;
         if (c == '\n' || c == '\r' || (out_buf_ptr - stream_buffer) >= PrintBufferSize) {
            *out_buf_ptr = 0;
            out_buf_ptr = stream_buffer;
            for (unsigned i = 0; i < PrintBufferSize && stream_buffer[i]; i++) {
#ifdef UART3_DEBUG
               while (PeripheralMemoryMap.UART3.FR->tx_fifo_full);
               PeripheralMemoryMap.UART3.DR->data = static_cast<uint8_t>(stream_buffer[i]);
#else
               while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
               PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(stream_buffer[i]);
#endif
            }
         }
      }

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
         cxx::format<stdout_>(nullptr, "\x1b[38;5;213m\e[1m%s\e[0m: ", buf);
      }
   } // namespace internal

   [[maybe_unused]]
   static int print(const char* fmt, ...) {
      va_list args;
      va_start(args, fmt);
      int ret = -1;
      ret = cxx::vformat<internal::stdout_>(nullptr, fmt, args);
      va_end(args);
      return ret;
   }

#ifdef ENABLE_USER_LOGS
   template <typename... Ts>
   struct log {
      log(const char* format, Ts&&... ts,
          const std::source_location& loc = std::source_location::current()) {
         const auto id = thread::get_tid();
         cxx::format<internal::stdout_>(nullptr, "\x1b[38;5;213m[%03d]\e[0m ", id);
         internal::print_fn_name(loc);
         print(format, cxx::forward<Ts>(ts)...);
      }
   };

   template <typename... Ts>
   log(const char*, Ts&&... args) -> log<Ts...>;
#else
   [[maybe_unused]]
   static void log(const char* format, ...) {
      (void)format;
   }
#endif

} // namespace user