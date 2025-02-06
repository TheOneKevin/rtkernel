#include "core/slab.h"

#include <cxx/units.h>
#include <cxx/util.h>
#include <libkernel/stdio.h>

static uint64_t bump_ptr;

void core::slab::init() { bump_ptr = 10_MiB; }

Result<void*> core::slab::alloc(size_t size, size_t alignment) {
   bump_ptr = cxx::align_up(bump_ptr, alignment);
   auto result = reinterpret_cast<void*>(bump_ptr);
   bump_ptr += size;
   return result;
}

void core::slab::free(void* obj) { (void)obj; }
