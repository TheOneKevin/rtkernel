#include "core/pmm.h"

#include <cxx/units.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>

#include "core/loader.h"

using namespace core::pmm;

static Page* pfndb_arr_start;
static Page* pfndb_arr_end;
static PageList pfndb_freelist{};
static uint64_t n_freePages;
static uint64_t n_totalPages;

void core::pmm::init(loader::LoaderData& args) {
   // Since the freelist is with loader addresses, we need to re-create
   // the freelist so the addresses are now within the kernel aspace.
   pfndb_arr_start = reinterpret_cast<Page*>(args.pfndb_range.start + loader::KernelOffset);
   pfndb_arr_end = reinterpret_cast<Page*>(args.pfndb_range.end + loader::KernelOffset);
   n_freePages = 0;
   n_totalPages = 0;
   for (auto* page = pfndb_arr_start; page != pfndb_arr_end; page++) {
      if (cxx::bits<0, 0>(page->flags) == 0) {
         n_freePages++;
         pfndb_freelist.push_back(page);
      }
      n_totalPages++;
   }
   // Print some early statistics about the allocator
   libkernel::log("PMM initialized with %lld/%lld free pages (%lld allocated)\r\n",
                  n_freePages,
                  n_totalPages,
                  n_totalPages - n_freePages);
}

void* core::pmm::alloc_page() {
   assert(false, "Not implemented");
   return nullptr;
}