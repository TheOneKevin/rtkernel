#include "libkernel/stdio.h"
#include "platform/arch.h"

extern "C" void userspace_entry() {
   libkernel::out("Hello from the userspace!\r\n");
   for(;;);
}
