#pragma once

#include <cxx/source_location.h>
#include <cxx/util.h>

namespace libkernel {

   int out(const char* format, ...);
   int err(const char* format, ...);
   int log_internal(std::source_location const&, const char*, ...);

#ifdef ENABLE_LOGS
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
#else
   [[maybe_unused]] static void log(const char* format, ...) { (void)format; }
#endif

}; // namespace libkernel
