#pragma once

#include "platform/gic.h"
#include "platform/systimer.h"
#include "platform/uart.h"

namespace platform::regs {

   /**
    * @brief
    * Memory map for the kernel to easily grab registers from
    */
   struct MemoryMap {
      // Ref: BCM2711 Arm Peripherals, 11.5., Register View
      [[no_unique_address]] uart::UartReg<0x201000> UART0;
      [[no_unique_address]] uart::UartReg<0x201600> UART3;
      // Ref: BCM2711 Arm Peripherals, 10.1., Overview
      [[no_unique_address]] systimer::SysTimerReg<0x3000> SysTimer;
      // Ref: BCM2711 Arm Peripherals, 6.5.1. GIC-400 Base Address
      // I didn't find the base address for GICD and GICC, they come from the lecture notes
      [[no_unique_address]] gic::GICDReg<0x1841000> GICD;
      [[no_unique_address]] gic::GICCReg<0x1842000> GICC;
   };
   static_assert(sizeof(MemoryMap) == 1);

}; // namespace platform::regs

namespace platform {

   /**
    * @brief The full register memory map of the platform.
    */
   extern regs::MemoryMap PeripheralMemoryMap;

   /**
    * @brief Initialize the STDOUT serial port for the kernel to dump logs.
    */
   void init_uart0();

   /**
    * @brief Initialize the UART3 serial port for Marklin.
    */
   void init_uart3();

} // namespace platform
