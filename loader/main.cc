#include <cxx/units.h>
#include <libkernel/stdio.h>

#include "loader.h"
#include "platform/legacy_platform.h"
#include "platform/platform.h"

extern "C" void kernel_main();

/**
 * @brief
 * Table descriptor for 4KiB granule and 48-bit output address.
 * Ref. D.8.3.1.1 Arm Architecture Reference Manual (DDI 0487).
 */
struct PACKED TableDescriptor final {
   uint8_t valid : 1;
   uint8_t table : 1 = 1;
   uint16_t ignored0 : 10 = 0;
   /// @brief
   uint64_t table_phys_addr : 36;
   uint16_t ignored1 : 11 = 0;
   /// @brief Hierarchical Privileged eXecute Never bit
   uint8_t pxn_table : 1 = 0;
   /// @brief Hierarchical Unprivileged eXecute Never bit
   uint8_t uxn_table : 1 = 0;
   /// @brief Hierarchical Access Privilege bits, see Table D8-64
   uint8_t ap_table : 2 = 0b00;
   uint8_t ignored3 : 1 = 0;
};
static_assert(sizeof(TableDescriptor) == 8, "TableDescriptor must be 64-bits!");

/**
 * @brief
 * Page descriptor for 4KiB granule and 48-bit output address.
 * Ref. D.8.3.1.2 Arm Architecture Reference Manual (DDI 0487)
 */
struct PACKED PageDescriptor final {
   uint8_t valid : 1;
   uint8_t table : 1 = 1;
   /// @brief See D8.6.1 Stage 1 memory type and Cacheability attributes
   uint8_t attr_index : 3;
   /// @brief Non-Secure: When set to 1, allow non-secure access
   uint8_t ns : 1 = 1;
   /// @brief See Table D8-63 Data access permissions
   uint8_t ap : 2;
   /// @brief See Table D8-95 Stage 1 Shareability attributes. Only applies
   /// to normal cacheable memory. Set to 0 for default behaviour (non-shared).
   uint8_t sh : 2 = 0;
   /// @brief Can be hardware managed, however SW should set this to 1
   /// otherwise a TLB fault is generated for this entry
   uint8_t access_flag : 1 = 1;
   /// @brief When 0, this entry is loaded into the TLB for all ASIDs
   uint8_t non_global : 1 = 0;
   /// @brief Physical address (output address) of translation
   uint64_t phys_addr : 38;
   uint8_t guarded_page : 1 = 0;
   uint8_t dirty_bit_mod : 1 = 0;
   /// @brief Leave this field as 0
   uint8_t contiguous : 1 = 0;
   /// @brief Hierarchical Privileged eXecute Never bit
   uint8_t pxn_table : 1 = 0;
   /// @brief Hierarchical Unprivileged eXecute Never bit
   uint8_t uxn_table : 1 = 0;
   uint16_t ignored3 : 9 = 0;
};
static_assert(sizeof(PageDescriptor) == 8, "TableDescriptor must be 64-bits!");

static inline uint64_t read_tcr_el1() {
   uint64_t value;
   asm volatile("MRS %0, TCR_EL1" : "=r"(value));
   return value;
}

static inline void write_tcr_el1(uint64_t value) {
   asm volatile("MSR TCR_EL1, %0" ::"r"(value)); //
}

static inline uint64_t read_ttbr0_el1() {
   uint64_t value;
   asm volatile("MRS %0, TTBR0_EL1" : "=r"(value));
   return value;
}

static inline void write_ttbr0_el1(uint64_t value) {
   asm volatile("MSR TTBR0_EL1, %0" ::"r"(value));
}

static inline uint64_t read_ttbr1_el1() {
   uint64_t value;
   asm volatile("MRS %0, TTBR1_EL1" : "=r"(value));
   return value;
}

static inline void write_ttbr1_el1(uint64_t value) {
   asm volatile("MSR TTBR1_EL1, %0" ::"r"(value));
}

static inline uint64_t read_id_aa64mmfr1_el1() {
   uint64_t value;
   asm volatile("MRS %0, ID_AA64MMFR1_EL1" : "=r"(value));
   return value;
}

static inline void write_mair_el1(uint64_t value) {
   asm volatile("MSR MAIR_EL1, %0" ::"r"(value)); //
}

extern "C" void loader_main() {
   platform::legacy::gpio_init();
   platform::init_uart0();
   libkernel::out("Hello, World!\r\n");
   libkernel::out("There are %llu bytes in 1 GiB.\r\n", 1_GiB);
   libkernel::out("Loader ranges from 0x%llX to 0x%llX.\r\n", &loader_begin_, &loader_end_);
   libkernel::out("TCR_EL1 = 0x%llX\r\n", read_tcr_el1());
   libkernel::out("ID_AA64MMFR1_EL1 = 0x%llX\r\n", read_id_aa64mmfr1_el1());
   (void)&write_ttbr0_el1;
   (void)&write_ttbr1_el1;
   (void)&read_ttbr0_el1;
   (void)&read_ttbr1_el1;
   write_tcr_el1(
         // Set TG1 = 0b10 => 4KB graunlarity for TTBR1
         (0b10ULL << 30) |
         // Set T1SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL << 16) |
         // Set TG0 = 0b00 => 4KB graunlarity for TTBR0
         (0b00ULL << 14) |
         // Set T0SZ = 16 => 48bit virtual address for TTBR0
         (0b10000ULL));
   write_mair_el1(
         // Entry 0: Device type, nG/nR/nE
         //          non-Gather, non-Reorder, non-Eary-Write-Ack
         (0b0000'0000) |
         // Entry 1: Normal type
         //          Inner Write-Back, Read + Write Allocates
         //          Outer Write-Back, Read + Write Allocates
         (0b1111'1111 << 8));
   libkernel::out("TCR_EL1 = 0x%llX\r\n", read_tcr_el1());
   kernel_main();
}
