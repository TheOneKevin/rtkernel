#pragma once

#include <cxx/format.h>
#include <printf/printf.h>
#include <user/thread.h>

#include <cstdio>
#include <cstring>

namespace user {
   namespace internal {
      // Put character as a log (instead of stdout/err)
      extern "C" WEAK void putchar_log_(char c);
      // Redirect to the C library output
      static void stdout_(char c, void*) {
#ifdef USE_BLOCKING_IO
         putchar_log_(c);
#else
         putchar(c);
#endif
      }
      // Redirect to the log stream
      static void stdlog_(char c, void*) { putchar_log_(c); }
      // Print function name straight into the output stream for logging
      constexpr void print_fn_name(std::source_location const& loc) {
         enum class State { BEGIN, FOUND_SPACE, END };
         auto name = loc.function_name();
         char buf[std::strlen(name) + 1];
         State state = State::BEGIN;
         int j = 0;
         for (auto i = 0U; i < std::strlen(name); i++) {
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
         fctprintf(internal::stdlog_, nullptr, "\x1b[38;5;213m\e[1m%s\e[0m: ", buf);
      }
   } // namespace internal

   [[maybe_unused]]
   FORMAT_PRINTF(1, 2) static int print(const char* fmt, ...) {
      int ret;
      va_list args;
      va_start(args, fmt);
      ret = vfctprintf(internal::stdout_, nullptr, fmt, args);
      va_end(args);
      return ret;
   }

#if defined(ENABLE_USER_LOGS) && !defined(DISABLE_USER_LOGS)
   template <typename... Ts>
   struct log {
      log(const char* format, Ts&&... ts,
          const std::source_location& loc = std::source_location::current()) FORMAT_PRINTF(2, 3) {
         const auto id = thread::get_tid();
         fctprintf(internal::stdlog_, nullptr, "\x1b[38;5;213m[%03ld]\e[0m ", long(id));
         internal::print_fn_name(loc);
         fctprintf(internal::stdlog_, nullptr, format, std::forward<Ts>(ts)...);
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