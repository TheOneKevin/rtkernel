#pragma once

#include "platform/register.h"

namespace platform::regs::gic {

   // GIC Distributor register map and CPU interface register map
   // Ref: 4.1.2 & 4.1.3 ARM Generic Interrupt Controller Architecture v2.0
   template <uint64_t Base>
   struct GICDReg {
      [[no_unique_address]] Register<Base, 0x000, uint32_t> CTLR;

      // FIXME(kevin): Make register bank/array?
      // GICD_ISENABLER3 used for IRQ ID 96 to 127 since they / 32 = 3
      // Offset = 0x100 (GICD_ISENABLER0) + 4 (bytes per regoster) * 3 = 0x10C
      [[no_unique_address]] Register<Base, 0x10c, uint32_t> ISENABLER3;

      // GICD_ISACTIVER3 used for IRQ ID 96 to 127 since they / 32 = 3
      // Offset = 0x380 (GICD_ISACTIVER0) + 4 (bytes per regoster) * 3 = 0x38C
      [[no_unique_address]] Register<Base, 0x38c, uint32_t> ISACTIVER3;

      // GICD_ITARGETSR24 used for IRQ ID 96 to 99 since they / 4 = 24
      // Offset = 0x800 (GICD_ITARGETSR0) + 4 (bytes per regoster) * 24 = 0x860
      [[no_unique_address]] Register<Base, 0x860, uint32_t> ITARGETSR24;
   };

   template <uint64_t Base>
   struct GICCReg {
      [[no_unique_address]] Register<Base, 0x0000, uint32_t> CTLR;
      [[no_unique_address]] Register<Base, 0x0004, uint32_t> PMR;
      [[no_unique_address]] Register<Base, 0x000c, uint32_t> IAR;
      [[no_unique_address]] Register<Base, 0x0010, uint32_t> EOIR;
   };

} // namespace platform::regs::gic
