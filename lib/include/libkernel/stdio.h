#pragma once
#include <cxx/source_location.h>
#include <cxx/util.h>
#include <stdarg.h>

namespace libkernel {
   constexpr int COUT = 0;
   constexpr int CERR = 1;
   constexpr int CLOG = 2;

   int out(const char* format, ...);
   int err(const char* format, ...);

   int log_internal(std::source_location, const char*, ...);

   template <typename... Ts>
   struct log {
      log(const char* format,
          Ts&&... ts,
          const std::source_location& loc = std::source_location::current()) {
         log_internal(loc, format, cxx::forward<Ts>(ts)...);
      }
   };
   template <typename... Ts>
   log(const char*, Ts&&... args) -> log<Ts...>;

   /**
    * Formats a string
    * @param  buf     The buffer to contain the formatted string
    * @param  fmt     The string containing the formats
    * @param  args    The arguments for the formats
    * @return         The number of characters written
    */
   int vsprintf(char* buf, const char* fmt, va_list args);

   /**
    * Formats a string
    * @param  buf     The buffer to contain the formatted string
    * @param  fmt     The string containing the formats
    * @param  ...     The arguments for the formats
    * @return         The number of characters written
    */
   int sprintf(char* buf, const char* fmt, ...);

}; // namespace libkernel
