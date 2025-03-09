#pragma once

#include <cxx/source_location.h>
#include <cxx/utility.h>

/**
 * @brief Kernel log message types. This is not really a log level because
 * we can enable multiple types at once.
 */
enum class LL : uint8_t {
   /// @brief General purpose. Used for boot-up messages or one-time messages.
   /// messages. Not good for system calls or recurring messages.
   NORMAL = 0b0000'0001,
   /// @brief Used to make a log message red. Good to display the initial
   /// error message, but NOT for error details.
   ERROR = 0b0000'0010,
   /// @brief Used to make a log message yellow. Good to display initial
   /// warning, but NOT for warning details.
   WARNING = 0b0000'0100,
   /// @brief Used to trace system calls. These are used to debug system call
   /// interactions from user-mode.
   SYSCALL = 0b0000'1000,
   /// @brief Used to trace every kernel entry/exit event, and actions within.
   /// Your screen will certainly be very busy if enabled.
   DEBUG = 0b0001'0000,
   /// @brief Used to display a warning, but we don't really care that much
   /// about it -- used for debugging and to output SOFT failures.
   VERBOSE_WARNING = 0b0010'0000,
   /// @brief One level under DEBUG in terms of verbosity.
   VERBOSE = 0b0100'0000,
   /// @brief Log all events
   EVENT = 0b1000'0000
};

namespace libkernel {

   int out(const char* format, ...);
   int err(const char* format, ...);
   int _log_internal(LL, std::source_location const&, const char*, ...);

   static inline bool _log_type_enabled(LL ty) {
      extern LL kernel_log_mask;
      uint8_t x = static_cast<uint8_t>(ty);
      uint8_t y = static_cast<uint8_t>(kernel_log_mask);
      return x & y;
   }

   static inline void set_log_mask(uint8_t mask) {
      extern LL kernel_log_mask;
      kernel_log_mask = static_cast<LL>(mask);
   }

#ifdef ENABLE_KERNEL_LOGS

   template <typename... Ts>
   struct log {
      log(const char* format, Ts&&... ts,
          const std::source_location& loc = std::source_location::current()) {
         log(LL::NORMAL, format, cxx::forward<Ts>(ts)..., loc);
      }

      log(LL ty, const char* format, Ts&&... ts,
          const std::source_location& loc = std::source_location::current()) {
         if (_log_type_enabled(ty)) _log_internal(ty, loc, format, cxx::forward<Ts>(ts)...);
      }
   };

   template <typename... Ts>
   log(const char*, Ts&&... args) -> log<Ts...>;

   template <typename... Ts>
   log(LL level, const char*, Ts&&... args) -> log<Ts...>;

#else
   [[maybe_unused]]
   static void log(const char*, ...) {}

   [[maybe_unused]]
   static void log(LL, const char*, ...) {}
#endif

}; // namespace libkernel
