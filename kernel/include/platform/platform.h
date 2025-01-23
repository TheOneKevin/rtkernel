#pragma once

#include "platform/systimer.h"
#include "platform/uart.h"

namespace platform::regs {

   /**
    * @brief
    * Memory map for the kernel to easily grab registers from
    */
   struct MemoryMap {
      // Ref: BCM2711 Arm Peripherals, 11.5., Register View
      [[no_unique_address]] uart::UartReg<0xfe201000> UART0;
      // Ref: BCM2711 Arm Peripherals, 10.1., Overview
      [[no_unique_address]] systimer::SysTimerReg<0xfe003000> SysTimer;
   };
   static_assert(sizeof(MemoryMap) == 1);

}; // namespace platform::regs

namespace platform {

   /**
    * @brief The full register memory map of the platform.
    */
   extern regs::MemoryMap PeripheralMemoryMap;

   /**
    * @brief
    * Called by the kernel main function to initialize the platform-sepecific
    * features, such as GPIO, UART, timers and interrupts.
    */
   void init();

   /**
    * @brief
    * Initialize the STDOUT serial port for the kernel to dump logs.
    */
   void init_uart0();

   /**
    * @brief
    * Mask all interrupts in the current core.
    */
   static inline void disable_interrupts() { asm volatile("wfe"); }

} // namespace platform
