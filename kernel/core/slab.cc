#include "core/slab.h"

#include <cxx/units.h>
#include <cxx/utility.h>
#include <libkernel/print.h>
#include "core/vm.h"
#include "platform/arch.h"
#include "platform/mmu.h"

/// @brief Pointer (vaddr) to the end of the last allocation
static uint64_t bump_ptr;
/// @brief Pointer (vaddr) to beginning of the unmapped region
static uint64_t mapped_end_ptr;
extern "C" int kernel_end_;

void core::slab::init() {
   // Start the heap 2 pages past the end of the kernel image
   uint64_t kernel_end_vaddr = reinterpret_cast<uint64_t>(&kernel_end_);
   bump_ptr = cxx::align_up(kernel_end_vaddr, 4_KiB) + 8_KiB;
   mapped_end_ptr = bump_ptr;
   libkernel::log("Slab allocator initialized, bump_ptr = 0x%016llx\r\n", bump_ptr);
}

Result<void*> core::slab::alloc(size_t size, size_t alignment) {
   // Allocate the result from the bump pointer
   auto ptr_start = cxx::align_up(bump_ptr, alignment);
   auto result = reinterpret_cast<void*>(ptr_start);
   auto new_bump = ptr_start + size;

   // Check if the bump pointer is now past the end of the mapped region.
   // If so, allocate pages it needs and update mapped_end_ptr.
   mem::PageList out{};
   while (new_bump >= mapped_end_ptr) {
      auto res1 = core::mem::alloc_page(out);
      if (!res1) {
         core::mem::free_pages(cxx::move(out));
         return res1.status();
      }
      auto res2 = core::mem::map(mapped_end_ptr, platform::mmu::PageDescriptor{
         .valid = 1,
         .attr_index = 1,
         .ap = 0,
         .phys_addr = res1.unwrap() / 4_KiB,
         .pxn_table = 1
      }, out);
      if (!res2) {
         core::mem::free_pages(cxx::move(out));
         return res2.status();
      }
      platform::arch::flush_tlb_at(mapped_end_ptr);
      mapped_end_ptr += 4_KiB;
   }
   
   bump_ptr = new_bump;
   return result;
}

void core::slab::free(void* obj) { (void)obj; }
