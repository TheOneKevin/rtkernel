#include "core/pmm.h"

#include <cxx/units.h>
#include <libkernel/stdio.h>

static uint64_t bump_ptr;

void core::pmm::init() {
   // Bootstrap our PMM
   bump_ptr = 512_MiB;
}

void* core::pmm::alloc_page() {
   void* ret = reinterpret_cast<void*>(bump_ptr);
   libkernel::log("Allocated page at: 0x%llX\r\n", bump_ptr);
   bump_ptr += 4_KiB;
   return ret;
}