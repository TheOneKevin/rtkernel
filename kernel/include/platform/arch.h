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
      asm volatile("MSR SP_EL0, %0" ::"r"(value));
   }

   static inline void write_elr_el1(uint64_t value) {
      asm volatile("MSR ELR_EL1, %0" ::"r"(value));
   }

} // namespace platform::arch
