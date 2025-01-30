#include <cxx/units.h>
#include <libkernel/stdio.h>
#include <tar/tar.h>

#include "cxx/util.h"
#include "loader.h"
#include "platform/arch.h"
#include "platform/legacy_platform.h"

extern "C" [[noreturn]] void loader_main() {
   // Set up pre-kernel printing routines
   platform::legacy::gpio_init();
   platform::legacy::uart_config_and_enable(1);
   libkernel::log("Hello from the loader!\r\n");
   libkernel::log("Loader ranges from 0x%08llX to 0x%08llX.\r\n", &loader_begin_, &loader_end_);
   libkernel::log("Now dumping INITRD contents...\r\n---\r\n");

   // Go through the initrd and find the kernel, as well as the end of the image
   uint8_t const* initrd_end = &loader_end_;
   for (auto& file : tar::Parser{&loader_end_}) {
      libkernel::log(
            "     NAME = %s\r\n"
            "     SIZE = %lld bytes\r\n"
            " OCT_SIZE = %s\r\n"
            "    MAGIC = %s\r\n"
            "---\r\n",
            file.header->name,
            file.size,
            file.header->size,
            file.header->magic);
      initrd_end = static_cast<uint8_t const*>(file.file) + file.size;
      // FIXME(kevin): Check integrity of the file, then find the kernel ELF
      // image and then load it.
   }
   initrd_end += 512 * 2;
   libkernel::log("End of INITRD dump\r\n");

   // Now bootstrap the physical memory allocator
   bootstrap_pmm(cxx::align_up(reinterpret_cast<uintptr_t>(initrd_end), 4_KiB));
   bootstrap_paging();

   platform::arch::halt();
}
