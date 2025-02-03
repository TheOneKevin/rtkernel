#pragma once

#include <stdint.h>

namespace platform::arch {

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

   static inline uint64_t read_spsr_el1() {
      uint64_t value;
      asm volatile("MRS %0, SPSR_EL1" : "=r"(value));
      return value;
   }

   static inline void write_spsr_el1(uint64_t value) {
      asm volatile("MSR SPSR_EL1, %0" ::"r"(value));
   }

   static inline void write_sp_el0(uint64_t value) {
      asm volatile("MSR SP_EL0, %0" ::"r"(value)); //
   }

   static inline void write_elr_el1(uint64_t value) {
      asm volatile("MSR ELR_EL1, %0" ::"r"(value)); //
   }

   static inline uint64_t read_esr_el1() {
      uint64_t value;
      asm volatile("MRS %0, ESR_EL1" : "=r"(value));
      return value;
   }

   static inline void write_vbar_el1(uint64_t value) {
      asm volatile("MSR VBAR_EL1, %0" ::"r"(value));
   }

   static inline void write_sctlr_el1(uint64_t value) {
      asm volatile("MSR SCTLR_EL1, %0" ::"r"(value));
   }

   /**
    * @brief Disable interrupts by setting DAIFSet bits
    */
   static inline void disable_interrupts(void) {
      // Sets all DAIF bits (Debug, SError, IRQ, FIQ)
      asm volatile("msr DAIFSet, #0xf");
   }

   /**
    * @brief Enable interrupts by clearing DAIFClr bits
    */
   static inline void enable_interrupts(void) {
      // Clears all DAIF bits
      asm volatile("msr DAIFClr, #0xf");
   }

   /**
    * @brief Disable interrupts & force the processor into a low-power state
    */
   [[noreturn]] static inline void halt() {
      disable_interrupts();
      while (1) asm volatile("wfi");
   }

   /**
    * @brief Flushes the entire TLB. See:
    * https://f.osdev.org/viewtopic.php?t=36412
    */
   static inline void flush_tlb() {
      asm volatile("isb" ::: "memory");
      asm volatile("tlbi VMALLE1" ::: "memory");
      asm volatile("dsb ISH" ::: "memory");
      asm volatile("isb" ::: "memory");
   }

} // namespace platform::arch
