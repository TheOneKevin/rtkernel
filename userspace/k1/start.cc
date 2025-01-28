#include "libkernel/stdio.h"
#include "platform/arch.h"
#include <user/thread.h>

extern "C" [[noreturn]] void userspace_entry() {
   libkernel::out("Hello from the userspace!\r\n");

   auto id = user::thread::my_tid();
   libkernel::out("Syscall returned 0x%llX\r\n", id);

   // Need asm volatile inside for loop otherwise compiler
   // will optimize this entire thing out
   for (;;) asm volatile("wfi");
}
