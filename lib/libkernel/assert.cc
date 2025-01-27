#include <libkernel/assert.h>

#include "platform/arch.h"

void assert(bool condition, std::source_location const& loc) {
   // FIXME(kevin): Implement
   (void)condition;
   (void)loc;
}

void assert(bool condition, const char* message, std::source_location const& loc) {
   // FIXME(kevin): Implement
   (void)condition;
   (void)message;
   (void)loc;
}

void NORETURN panic(const char* message, std::source_location const& loc) {
   // FIXME(kevin): Implement
   (void)message;
   (void)loc;
   platform::arch::halt();
}
