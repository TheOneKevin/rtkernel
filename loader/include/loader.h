#pragma once

#include <stdint.h>

#include "core/loader.h"
#include "platform/mmu.h"

extern "C" uint8_t loader_begin_;
extern "C" uint8_t loader_end_;

namespace loader {

   void bootstrap_pmm(uintptr_t initrd_end);
   void bootstrap_paging();
   uint64_t alloc_page_phys(PageList& out);
   void map(uint64_t va, platform::mmu::PageDescriptor pa, PageList& out);
   void map_range(Range pa, uint64_t offset, platform::mmu::PageDescriptor pd, PageList& out);

}; // namespace loader
