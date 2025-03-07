#pragma once

#include <cxx/source_location.h>
#include <cxx/utility.h>
#include <libkernel/print.h>
#include <platform/arch.h>

[[noreturn]] [[maybe_unused]]
static void panic(const char* message,
                  std::source_location const& loc = std::source_location::current()) {
   libkernel::err(
         "Kernel panicked at %s:%d\r\n"
         "                in \"%s\"\r\n"
         "Reason: %s\r\n",
         loc.file_name(), loc.line(), loc.function_name(), message);
   platform::arch::halt();
}

#ifdef ENABLE_KERNEL_ASSERTS
[[maybe_unused]]
static void assert(bool condition,
                   std::source_location const& loc = std::source_location::current()) {
   if (!condition) [[unlikely]] {
      libkernel::err(
            "Assert failed at %s:%d\r\n"
            "              in \"%s\"\r\n",
            loc.file_name(), loc.line(), loc.function_name());
      platform::arch::halt();
   }
}

[[maybe_unused]]
static void assert(bool condition, const char* message,
                   std::source_location const& loc = std::source_location::current()) {
   if (!condition) [[unlikely]] {
      libkernel::err(
            "Assert failed at %s:%d\r\n"
            "              in \"%s\"\r\n"
            "Reason: %s\r\n",
            loc.file_name(), loc.line(), loc.function_name(), message);
      platform::arch::halt();
   }
}
#else
[[maybe_unused]]
static void assert(bool condition,
                   std::source_location const& loc = std::source_location::current()) {
   if (!condition) {
      (void)loc;
      platform::arch::halt();
   }
}

[[maybe_unused]]
static void assert(bool condition, const char* message,
                   std::source_location const& loc = std::source_location::current()) {
   if (!condition) {
      (void)loc;
      (void)message;
      platform::arch::halt();
   }
}
#endif
