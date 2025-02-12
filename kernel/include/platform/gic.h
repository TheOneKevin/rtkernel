#pragma once

#include "platform/register.h"

namespace platform::regs::gic {

   template <uint64_t Base>
   struct GICDReg {
      [[no_unique_address]] Register<Base, 0x0, uint32_t> GICD_CTLR;

      // GICD_ISENABLER3, used for interrupt 96 to 127 since they / 32 = 3
      // Offset = 0x100 (GICD_ISENABLER0) + 4 * 3 = 0x10C
      [[no_unique_address]] Register<Base, 0x10c, uint32_t> GICD_ISENABLER3;

      // GICD_ITARGETSR24, used for interrupt 96 to 99 since they / 4 = 24
      // Offset = 0x800 (GICD_ITARGETSR0) + 4 * 24 = 0x860
      [[no_unique_address]] Register<Base, 0x860, uint32_t> GICD_ITARGETSR24;
   };

   template <uint64_t Base>
   struct GICCReg {
      [[no_unique_address]] Register<Base, 0x0, uint32_t> GICC_CTLR;
   };

} // namespace platform::regs::gic
