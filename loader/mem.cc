#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <cxx/utility.h>
#include <libkernel/assert.h>
#include <libkernel/print.h>

#include "core/loader.h"
#include "core/constants.h"
#include "core/vm.h"
#include "loader.h"
#include "platform/arch.h"
#include "platform/mmu.h"

using namespace loader;
using platform::mmu::PageDescriptor;
using platform::mmu::TableDescriptor;

static core::mem::Page* pfndb_arr;
static PageList pfndb_freelist;
static TableDescriptor* l0table_lo;
static TableDescriptor* l0table_hi;
LoaderData loader::gLoaderData{};
PageList loader::KernelPages;
PageList loader::LoaderPages;

/**
 * Our physical memory map will look like this:
 *  > 0x0000_0000
 *       Free region
 *  > loader_start_addr
 *       Loader reserved region
 *  > initrd_end_addr == PFN DB start addr
 *       PFN DB reserved region
 *  > initrd_end_addr + sizeof_pfndb
 *       Free region
 *  > phys_mem_end
 *       Reserved region past here
 */
void loader::bootstrap_pmm(uintptr_t initrd_end_addr) {
   // 1. Grab the loader start address + end of physical memory
   //    Taken from Linux mem map: https://wiki.osdev.org/Raspberry_Pi_4
   const auto loader_start_addr = reinterpret_cast<uintptr_t>(&loader_begin_);
   const auto loader_end_addr = reinterpret_cast<uintptr_t>(&loader_end_);
   const uintptr_t phys_mem_end = 0x3b400000;
   // 2. Next, we calculate the number of pages we need to store the pfn_db.
   //    This is roughly going to be ~4 MiB of memory total.
   const auto n_phys_pages = phys_mem_end / 4_KiB;
   const auto sizeof_pfndb = cxx::align_up(n_phys_pages * sizeof(core::mem::Page), 4_KiB);
   const auto pfndb_start_addr = initrd_end_addr;
   const auto pfndb_end_addr = cxx::align_up(pfndb_start_addr + sizeof_pfndb, 4_KiB);
   libkernel::log("PMM reserved range: 0x%08llX - 0x%08llX\r\n", loader_start_addr, pfndb_end_addr);
   // 3. Initialize the linked list for the pfn, making sure the reserved
   //    pages are marked as "allocated".
   auto pfndb = reinterpret_cast<core::mem::Page*>(initrd_end_addr);
   pfndb_arr = pfndb;
   // NOTE: Memset to 0xFF for fuzzing any issues
   cxx::memset(pfndb_arr, 0xFF, sizeof_pfndb);
   for (auto i = 0UL; i < n_phys_pages; i++, pfndb++) {
      const auto paddr = i * 4_KiB;
      if (paddr >= loader_start_addr && paddr < pfndb_end_addr) {
         pfndb->flags = 1;
         continue;
      } else {
         pfndb->flags = 0;
         pfndb_freelist.push_back(pfndb);
      }
   }
   libkernel::log("PFN database initialized successfully: 0x%08llX - 0x%08llX\r\n",
                  pfndb_start_addr, pfndb_end_addr);
   // 4. Fill in the static variables to reserve this chunk of memory
   gLoaderData.loader_range = Range(loader_start_addr, loader_end_addr);
   gLoaderData.initrd_range = Range(loader_end_addr, initrd_end_addr);
   gLoaderData.pfndb_range = Range(pfndb_start_addr, pfndb_end_addr);
}

uint64_t loader::alloc_page_phys(PageList& out) {
   // Calculate i such that pfndb_arr[i] = page, this will give us the paddr
   auto page = pfndb_freelist.pop_back();
   auto i = page - pfndb_arr;
   auto paddr = i * 4_KiB;
   cxx::memset(reinterpret_cast<void*>(paddr), 0, 4_KiB);
   // Account for the allocated page
   out.push_back(page);
   page->flags = 1;
   return paddr;
}

void loader::map(uint64_t va, PageDescriptor pd, PageList& out) {
   // 1. Calculate all the table indices from the input address
   // See Figure D8-3 Arm Architecture Reference Manual (DDI 0487)
   auto l3idx = cxx::bits<20, 12>(va);
   auto l2idx = cxx::bits<29, 21>(va);
   auto l1idx = cxx::bits<38, 30>(va);
   auto l0idx = cxx::bits<47, 39>(va);
   // 2. Figure out if we're in the LO or HI address space
   TableDescriptor* l0table;
   if (cxx::bits<63, 48>(va) == 0xFFFF) {
      l0table = l0table_hi;
   } else if (cxx::bits<63, 48>(va) == 0) {
      l0table = l0table_lo;
   } else {
      panic("The given virtual address is non-canonical!");
   }
   // 3. Now go through each level, allocating a table if needed
   if (!l0table[l0idx].valid) {
      l0table[l0idx] = UnifyDescriptors(TableDescriptor{
            .valid = 1,
            .table_phys_addr = alloc_page_phys(out) / 4_KiB,
      });
   }
   auto l1table = (TableDescriptor*)(l0table[l0idx].table_phys_addr * 4_KiB);
   if (!l1table[l1idx].valid) {
      l1table[l1idx] = UnifyDescriptors(TableDescriptor{
            .valid = 1,
            .table_phys_addr = alloc_page_phys(out) / 4_KiB,
      });
   }
   auto l2table = (TableDescriptor*)(l1table[l1idx].table_phys_addr * 4_KiB);
   if (!l2table[l2idx].valid) {
      l2table[l2idx] = UnifyDescriptors(TableDescriptor{
            .valid = 1,
            .table_phys_addr = alloc_page_phys(out) / 4_KiB,
      });
   }
   auto l3table = (PageDescriptor*)(l2table[l2idx].table_phys_addr * 4_KiB);
   // 4. Now we have the L3 table, populate it with the final translation
   l3table[l3idx] = pd;
}

void loader::map_range(Range pa, uint64_t offset, PageDescriptor pd, PageList& out) {
   for (uint64_t addr = pa.start; addr < pa.end; addr += 4_KiB) {
      PageDescriptor pd_dup{pd};
      pd_dup.phys_addr = addr / 4_KiB;
      loader::map(addr + offset, pd_dup, out);
   }
}

void loader::map_create_range(Range va, Range copy_from, PageDescriptor pd, PageList& out) {
   for (uint64_t v = va.start, offs = 0; v < va.end; v += 4_KiB, offs += 4_KiB) {
      // 1. Allocate and populate page with exactly the range in copy_from
      auto p = loader::alloc_page_phys(out);
      if (copy_from.start + offs < copy_from.end) {
         auto size = cxx::min(copy_from.end - copy_from.start - offs, 4_KiB);
         cxx::memcpy((void*)p, (void*)(copy_from.start + offs), size);
      }
      // 2. Build the descriptor and map it
      PageDescriptor pd_dup{pd};
      pd_dup.phys_addr = p / 4_KiB;
      loader::map(v, pd_dup, out);
   }
}

void loader::bootstrap_paging() {
   using namespace core;
   using namespace platform::arch;
   // 1. Prepare TCR for virtual memory mappings
   libkernel::log("ID_AA64MMFR1_EL1 = 0x%016llX\r\n", read_id_aa64mmfr1_el1());
   libkernel::log("TCR_EL1 = 0x%016llX\r\n", read_tcr_el1());
   write_tcr_el1(
         // Set TG1 = 0b10 => 4KB graunlarity for TTBR1
         (0b10ULL << 30) |
         // ORGN1 = 0b01 => Normal, Outer WB RA WA Cacheable
         (0b01 << 26) |
         // IRGN1 = 0b01 => Normal, Outer WB RA WA Cacheable
         (0b01 << 24) |
         // Set T1SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL << 16) |
         // Set TG0 = 0b00 => 4KB graunlarity for TTBR0
         (0b00ULL << 14) |
         // ORGN0 = 0b01 => Normal, Outer WB RA WA Cacheable
         (0b01 << 10) |
         // IRGN0 = 0b01 => Normal, Outer WB RA WA Cacheable
         (0b01 << 8) |
         // Set T0SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL));
   libkernel::log("TCR_EL1 = 0x%016llX\r\n", read_tcr_el1());
   // 2. Prepare the memory region definition
   write_mair_el1(
         // Entry 0: Device type, nG/nR/nE
         //          non-Gather, non-Reorder, non-Early-Write-Ack
         (0b0000'0000) |
         // Entry 1: Normal type
         //          Inner Write-Back, Read + Write Allocates
         //          Outer Write-Back, Read + Write Allocates
         (0b1111'1111 << 8));
   // 3. Allocate space for the L0 table, and set up recursive mapping.
   const auto l0table_lo_phys = alloc_page_phys(LoaderPages);
   l0table_lo = reinterpret_cast<TableDescriptor*>(l0table_lo_phys);
   l0table_lo[511] = UnifyDescriptors(TableDescriptor{
         .valid = 1,
         .table_phys_addr = l0table_lo_phys / 4_KiB,
   });
   const auto l0table_hi_phys = alloc_page_phys(KernelPages);
   l0table_hi = reinterpret_cast<TableDescriptor*>(l0table_hi_phys);
   l0table_hi[511] = UnifyDescriptors(TableDescriptor{
         .valid = 1,
         .table_phys_addr = l0table_hi_phys / 4_KiB,
   });
   // 4. Create the mappings
   //    Loader -> Loader (Identity Mapping)
   //    Loader -> Loader + Kernel Offset
   //    Pfndb  -> Pfndb  + Kernel Offset
   //    Initrd -> Initrd + Kernel Offset
   //    Device -> Device + Kernel Offset
   const PageDescriptor normal_desc{.valid = 1, .attr_index = 1, .ap = 0b00, .phys_addr = 0};
   const PageDescriptor ro_desc{.valid = 1, .attr_index = 1, .ap = 0b10, .phys_addr = 0};
   const PageDescriptor device_desc{.valid = 1, .attr_index = 0, .ap = 0b00, .phys_addr = 0};
   map_range(gLoaderData.loader_range, 0, normal_desc, LoaderPages);
   for(auto addr : DevicePages) {
      auto desc = device_desc;
      desc.phys_addr = addr / 4_KiB;
      loader::map(addr, desc, LoaderPages);
      loader::map(addr + KernelOffset, desc, KernelPages);
   }
   map_range(gLoaderData.loader_range, KernelOffset, normal_desc, KernelPages);
   map_range(gLoaderData.initrd_range, KernelOffset, ro_desc, KernelPages);
   map_range(gLoaderData.pfndb_range, KernelOffset, normal_desc, KernelPages);
   // 5. Write to TTBR0 and TTBR1
   write_ttbr0_el1(l0table_lo_phys);
   write_ttbr1_el1(l0table_hi_phys);
}
