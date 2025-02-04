#include "libkernel/stdio.h"

extern "C" [[noreturn]] void entry_thread() {
   libkernel::out("Hello from userspace!\r\n");
   for(;;) asm volatile("wfi");
}