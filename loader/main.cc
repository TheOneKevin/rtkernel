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
   libkernel::log("TCR_EL1 = 0x%llX\r\n", read_tcr_el1());
   libkernel::log("ID_AA64MMFR1_EL1 = 0x%llX\r\n", read_id_aa64mmfr1_el1());

   // Prepare TCR for virtual memory mappings
   write_tcr_el1(
         // Set TG1 = 0b10 => 4KB graunlarity for TTBR1
         (0b10ULL << 30) |
         // Set T1SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL << 16) |
         // Set TG0 = 0b00 => 4KB graunlarity for TTBR0
         (0b00ULL << 14) |
         // Set T0SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL));

   // Prepare the memory region definition
   write_mair_el1(
         // Entry 0: Device type, nG/nR/nE
         //          non-Gather, non-Reorder, non-Eary-Write-Ack
         (0b0000'0000) |
         // Entry 1: Normal type
         //          Inner Write-Back, Read + Write Allocates
         //          Outer Write-Back, Read + Write Allocates
         (0b1111'1111 << 8));


   libkernel::log("TCR_EL1 = 0x%llX\r\n", read_tcr_el1());
   kernel_main();
}
