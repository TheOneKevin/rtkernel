#include <libkernel/assert.h>
#include <libkernel/stdio.h>

#include "platform/arch.h"

void assert(bool condition, std::source_location const& loc) {
   if (!condition) [[unlikely]] {
      libkernel::err("Assertion failed at %s:%d in \"%s\"\r\n",
                     loc.file_name(),
                     loc.line(),
                     loc.function_name());
      platform::arch::halt();
   }
}

void assert(bool condition, const char* message, std::source_location const& loc) {
   if (!condition) [[unlikely]] {
      libkernel::err("Assertion failed at %s:%d in \"%s\"\nReason: %s\r\n",
                     loc.file_name(),
                     loc.line(),
                     loc.function_name(),
                     message);
      platform::arch::halt();
   }
}

void NORETURN panic(const char* message, std::source_location const& loc) {
   libkernel::err("Kernel panicked at %s:%d in \"%s\"\nReason: %s\r\n",
                  loc.file_name(),
                  loc.line(),
                  loc.function_name(),
                  message);
   platform::arch::halt();
}
