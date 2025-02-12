#pragma once

#include "platform/register.h"

namespace platform::regs::systimer {

   // Ref: BCM2711 Arm Peripherals, Table 166., System Timer Registers
   template <uint64_t Base>
   struct SysTimerReg {
      [[no_unique_address]] Register<Base, 0x00, uint32_t> CS;
      [[no_unique_address]] Register<Base, 0x04, uint32_t> CLO;
      [[no_unique_address]] Register<Base, 0x08, uint32_t> CHI;
      // C0 and C2 are reserved by the video core
      [[no_unique_address]] Register<Base, 0x10, uint32_t> C1;
      [[no_unique_address]] Register<Base, 0x18, uint32_t> C3;
   };

} // namespace platform::regs::systimer
