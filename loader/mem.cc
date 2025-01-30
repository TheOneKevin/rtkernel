#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <cxx/util.h>
#include <libkernel/stdio.h>

#include "core/pmm.h"
#include "loader.h"
#include "platform/arch.h"
#include "platform/mmu.h"

static core::pmm::Page* pfndb_arr;
static cxx::IntrusiveList<core::pmm::Page> pfndb_free_list;
static platform::mmu::TableDescriptor* l1table;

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
void bootstrap_pmm(uintptr_t initrd_end_addr) {
   // 1. Grab the loader start address + end of physical memory
   //    Taken from Linux mem map: https://wiki.osdev.org/Raspberry_Pi_4
   const auto loader_start_addr = reinterpret_cast<uintptr_t>(&loader_begin_);
   const uintptr_t phys_mem_end = 0x3b400000;
   // 2. Next, we calculate the number of pages we need to store the pfn_db.
   //    This is roughly going to be ~4 MiB of memory total.
   const auto n_phys_pages = phys_mem_end / 4_KiB;
   const auto sizeof_pfndb = cxx::align_up(n_phys_pages * sizeof(core::pmm::Page), 4_KiB);
   const auto pfndb_start_addr = initrd_end_addr;
   const auto pfndb_end_addr = pfndb_start_addr + sizeof_pfndb;
   libkernel::log("PMM reserved range: 0x%08llX - 0x%08llX\r\n", loader_start_addr, pfndb_end_addr);
   // 3. Initialize the linked list for the pfn, making sure the reserved
   //    pages are marked as "allocated".
   auto pfndb = reinterpret_cast<core::pmm::Page*>(initrd_end_addr);
   pfndb_arr = pfndb;
   for (auto i = 0UL; i < n_phys_pages; i++, pfndb++) {
      const auto paddr = i * 4_KiB;
      if (paddr >= loader_start_addr && paddr < pfndb_end_addr) {
         continue;
      } else {
         pfndb_free_list.push_back(pfndb);
      }
   }
   libkernel::log("PFN database initialized successfully: 0x%08llX - 0x%08llX\r\n",
                  pfndb_start_addr,
                  pfndb_end_addr);
}

uint64_t alloc_page_phys() {
   // Calculate i such that pfndb_arr[i] = page, this will give us the paddr
   auto page = pfndb_free_list.pop_back();
   auto i = page - pfndb_arr;
   auto paddr = i * 4_KiB;
   // Then, we can memset the page (only in the loader)
   cxx::memset(reinterpret_cast<void*>(paddr), 0, 4_KiB);
   return paddr;
}

void map(uint64_t va, uint64_t pa) {
   (void)va;
   (void)pa;
}

uint64_t bootstrap_paging() {
   using namespace platform::arch;

   // 1. Prepare TCR for virtual memory mappings
   libkernel::log("ID_AA64MMFR1_EL1 = 0x%016llX\r\n", read_id_aa64mmfr1_el1());
   libkernel::log("TCR_EL1 = 0x%016llX\r\n", read_tcr_el1());
   write_tcr_el1(
         // Set TG1 = 0b10 => 4KB graunlarity for TTBR1
         (0b10ULL << 30) |
         // Set T1SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL << 16) |
         // Set TG0 = 0b00 => 4KB graunlarity for TTBR0
         (0b00ULL << 14) |
         // Set T0SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL));
   libkernel::log("TCR_EL1 = 0x%016llX\r\n", read_tcr_el1());

   // 2. Prepare the memory region definition
   write_mair_el1(
         // Entry 0: Device type, nG/nR/nE
         //          non-Gather, non-Reorder, non-Eary-Write-Ack
         (0b0000'0000) |
         // Entry 1: Normal type
         //          Inner Write-Back, Read + Write Allocates
         //          Outer Write-Back, Read + Write Allocates
         (0b1111'1111 << 8));

   // 3. Allocate space for the L1 table, and set up recursive mapping
   auto l1table_phys = alloc_page_phys();
   l1table = reinterpret_cast<platform::mmu::TableDescriptor*>(l1table_phys);
   l1table[511] = platform::mmu::TableDescriptor{
         .valid = 1,
         .table_phys_addr = l1table_phys / 4_KiB,
   };
   return l1table_phys;
}
