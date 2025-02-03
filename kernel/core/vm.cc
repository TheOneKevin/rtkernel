#include "core/vm.h"

#include <cxx/new.h>
#include <cxx/units.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>

#include "core/loader.h"
#include "core/slab.h"
#include "core/thread.h"
#include "cxx/string.h"

using namespace core::mem;

static Page* pfndb_arr_start;
static Page* pfndb_arr_end;
static PageList pfndb_freelist{};
static uint64_t n_freePages;
static uint64_t n_totalPages;
PageList core::mem::InitrdVmo;

static inline uint64_t page_to_paddr(Page* p) {
   // Calculate i such that pfndb_arr[i] = page, this will give us the paddr
   auto i = p - pfndb_arr_start;
   return i * 4_KiB;
}

void core::mem::init(loader::LoaderData& args) {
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
   // Construct the initrd VMO
   InitrdVmo = PageList{};
   // Print some early statistics about the allocator
   libkernel::log("PMM initialized with %lld/%lld free pages (%lld allocated)\r\n",
                  n_freePages,
                  n_totalPages,
                  n_totalPages - n_freePages);
}

Result<uint64_t> core::mem::alloc_page(PageList& out) {
   if (pfndb_freelist.empty()) return E::OUT_OF_MEMORY;
   auto page = pfndb_freelist.pop_back();
   out.push_back(page);
   page->flags = 1;
   return page_to_paddr(page);
}

void core::mem::map(uint64_t va, platform::mmu::PageDescriptor pa, PageList& out) {
   (void)va;
   (void)pa;
   (void)out;
}

AddressSpace::AddressSpace(Page* l0table)
      : regions_{}, mmu_pages_{}, l0table_{page_to_paddr(l0table)} {
   mmu_pages_.push_back(l0table);
}

void AddressSpace::activate() {
   assert(&thread::current_thread->aspace == this);
   for (auto region : regions_) {
      (void)region->base_;
      (void)region->size_;
      (void)region->flags_;
   }
}

Result<Region*> AddressSpace::add_region(char const* name,
                                         uint64_t base,
                                         uint64_t size,
                                         Region::Flags flags) {
   auto buf = core::slab::alloc(sizeof(Region));
   if (!buf) return buf.status();
   auto region = new (buf.unwrap()) Region(base, size, flags);
   cxx::strncpy(region->name, name, 64);
   region->name[63] = 0;
   region->parent_ = this;
   regions_.push_back(region);
   return region;
}

Result<Region*> AddressSpace::add_region(char const* name,
                                         uint64_t base,
                                         PageList& vmo,
                                         Region::Flags flags) {
   (void)name;
   (void)base;
   (void)vmo;
   (void)flags;
   return E::INVALID;
}
