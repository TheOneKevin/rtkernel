#include "legacy_platform.h"

extern "C" void loader_main() {
   platform::legacy::gpio_init();
   platform::legacy::uart_config_and_enable(platform::legacy::CONSOLE);
   platform::legacy::uart_puts(platform::legacy::CONSOLE, "Hello, World!\n");
   for(;;);
}
