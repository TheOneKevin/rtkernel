#include <cxx/units.h>
#include <libkernel/stdio.h>
#include <tar/tar.h>

#include "loader.h"
#include "platform/arch.h"
#include "platform/legacy_platform.h"

extern "C" [[noreturn]] void loader_main() {
   platform::legacy::gpio_init();
   platform::legacy::uart_config_and_enable(1);
   libkernel::log("Hello from the loader!\r\n");
   libkernel::log("Loader ranges from 0x%llX to 0x%llX.\r\n", &loader_begin_, &loader_end_);
   libkernel::log("Now dumping INITRD contents...\r\n---\r\n");
   for (auto& file : tar::Parser{&loader_end_}) {
      libkernel::log(
            "     NAME = %s\r\n"
            "     SIZE = %lld bytes\r\n"
            "    MAGIC = %s\r\n"
            "---\r\n",
            file.header->name,
            file.size,
            file.header->magic);
      // FIXME(kevin): Check integrity of the file, then find the kernel ELF
      // image and then load it.
   }
   libkernel::log("End of INITRD dump.\r\n");
   platform::arch::halt();
}
