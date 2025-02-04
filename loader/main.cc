#include <cxx/units.h>
#include <libkernel/stdio.h>

#include "loader.h"
#include "platform/arch.h"
#include "platform/platform.h"

using namespace platform::arch;
extern "C" [[noreturn]] void kernel_main();

extern "C" [[noreturn]] void loader_main() {
   platform::init();
   libkernel::log("Hello, World!\r\n");
   libkernel::log("There are %llu bytes in 1 GiB.\r\n", 1_GiB);
   libkernel::log("Loader ranges from 0x%llX to 0x%llX.\r\n", &loader_begin_, &loader_end_);
   uint64_t sctlr_flags = 0;
   #ifndef DISABLE_I_CACHE
      libkernel::log("Enabled I cache\r\n");
      sctlr_flags |= (1 << 12);
   #endif
   #ifndef DISABLE_D_CACHE
      libkernel::log("Enabled D cache\r\n");
      sctlr_flags |= (1 << 2);
   #endif
   platform::arch::write_sctlr_el1(sctlr_flags);
   kernel_main();
}
