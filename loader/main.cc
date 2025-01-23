#include "platform/platform.h"
#include "platform/legacy_platform.h"
#include "libkernel/stdio.h"

extern "C" void loader_main() {
   platform::legacy::gpio_init();
   platform::init_uart0();
   libkernel::out("Hello, World %d!\n", 100);
   for(;;);
}
