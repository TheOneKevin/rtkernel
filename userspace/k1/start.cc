#include "libkernel/stdio.h"
#include "platform/arch.h"

extern "C" [[noreturn]] void userspace_entry() {
   libkernel::out("Hello from the userspace!\r\n");
   // Need asm volatile inside for loop otherwise compiler
   // will optimize this entire thing out
   for (;;) asm volatile("wfi");
}
