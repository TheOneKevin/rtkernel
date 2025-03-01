#pragma once

#include "platform/register.h"

namespace platform::regs::gic {

   /**
    * @brief RegisterBank is a collection of registers that are all the same size and type.
    * 
    * @tparam Base        The base address of the register bank.
    * @tparam StartOffset The starting offset of the register bank.
    * @tparam EndOffset   The ending offset of the register bank.
    * @tparam T           The type of the registers in the bank.
    */
   template <uint64_t Base, uint64_t StartOffset, uint64_t EndOffset, uint32_t BitsPerId>
   struct GicRegBank {
      static constexpr uint32_t BytesPerReg = 4;
      static constexpr uint32_t IdsPerReg = 32 / BitsPerId;
      static constexpr uint32_t Mask = (1ULL << BitsPerId) - 1ULL;
      static constexpr uint64_t Count = ((EndOffset - StartOffset) / 4) + 1;
      

      uint32_t read_irq_field(uint64_t irq_id_val) const ALWAYS_INLINE {
         uint32_t reg_idx = irq_id_val / IdsPerReg;
         uint32_t offset = (irq_id_val % IdsPerReg) * BitsPerId;
         // FIXME(frank): add back assert later
         // assert(reg_idx < Count, "Register index out of bounds");

         uint64_t address = Base + StartOffset + reg_idx * BytesPerReg + MmioBaseAddress;
         uint32_t reg_val = *reinterpret_cast<uint32_t volatile*>(address);
         return (reg_val >> offset) & Mask;
      }

      uint32_t update_irq_field(uint64_t irq_id_val, uint32_t other) const ALWAYS_INLINE {
         uint32_t reg_idx = irq_id_val / IdsPerReg;
         uint32_t offset = (irq_id_val % IdsPerReg) * BitsPerId;
         // assert(reg_idx < Count, "Register index out of bounds");

         uint64_t address = Base + StartOffset + reg_idx * BytesPerReg + MmioBaseAddress;
         uint32_t reg_val = *reinterpret_cast<uint32_t volatile*>(address);
         reg_val &= ~(Mask << offset);
         reg_val |= ((other & Mask) << offset);
         *reinterpret_cast<uint32_t volatile*>(address) = reg_val;   
         return reg_val;
      }
   };

   // Ref: ARM Generic Interrupt Controller Architecture v2.0
   //      4.1.2, Table 4-1 Distributor register map
   template <uint64_t Base>
   struct GICDReg {
      [[no_unique_address]] Register<Base, 0x000, uint32_t> CTLR;
      [[no_unique_address]] GicRegBank<Base, 0x100, 0x17C, 1> ISENABLER;
      [[no_unique_address]] GicRegBank<Base, 0x800, 0xBF8, 8> ITARGETSR;
      [[no_unique_address]] GicRegBank<Base, 0xC00, 0xCFC, 2> ICFGR;
   };

   // Ref: ARM Generic Interrupt Controller Architecture v2.0
   //      4.1.3, Table 4-2 CPU interface register map
   template <uint64_t Base>
   struct GICCReg {
      [[no_unique_address]] Register<Base, 0x0000, uint32_t> CTLR;
      [[no_unique_address]] Register<Base, 0x0004, uint32_t> PMR;
      [[no_unique_address]] Register<Base, 0x000C, uint32_t> IAR;
      [[no_unique_address]] Register<Base, 0x0010, uint32_t> EOIR;
   };

} // namespace platform::regs::gic
