#pragma once

#include "platform/register.h"

namespace platform::regs::systimer {

   // Ref: BCM2711 Arm Peripherals, Table 166., System Timer Registers
   template <uint32_t Base>
   struct SysTimerReg {
      [[no_unique_address]] Register<Base, 0x4, uint32_t> CLO;
      [[no_unique_address]] Register<Base, 0x8, uint32_t> CHI;
   };

} // namespace platform::regs::systimer
