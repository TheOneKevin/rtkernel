#include <cxx/units.h>
#include <libkernel/stdio.h>

#include "loader.h"
#include "platform/arch.h"
#include "platform/legacy_platform.h"

extern "C" [[noreturn]] void loader_main() {
   platform::legacy::gpio_init();
   platform::legacy::uart_config_and_enable(1);
   libkernel::log("Hello from the loader!\r\n");
   libkernel::log("Loader ranges from 0x%llX to 0x%llX.\r\n", &loader_begin_, &loader_end_);
   platform::arch::halt();
}
