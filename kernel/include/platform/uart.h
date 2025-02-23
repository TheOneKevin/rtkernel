#pragma once

#include <stdint.h>

#include "platform/register.h"

namespace platform::regs::uart {

   // Ref: BCM2711 Arm Peripherals, Table 173., DR Register
   struct PACKED ALIGNED(4) DataReg {
      uint32_t data : 8;
      uint32_t framing_error : 1;
      uint32_t parity_error : 1;
      uint32_t break_error : 1;
      uint32_t overrun_error : 1;
      uint32_t reserved : 20;
   };

   // Ref: BCM2711 Arm Peripherals, Table 175., FR Register
   struct PACKED ALIGNED(4) FlagReg {
      uint32_t cts : 1;
      uint32_t reserved0 : 2;
      uint32_t busy : 1;
      uint32_t rx_fifo_empty : 1;
      uint32_t tx_fifo_full : 1;
      uint32_t rx_fifo_full : 1;
      uint32_t tx_fifo_empty : 1;
      uint32_t reserved1 : 24;
   };

   // Ref: BCM2711 Arm Peripherals, Table 179., LCRH Register
   struct PACKED ALIGNED(4) LineCtlReg {
      uint32_t send_brk : 1;
      uint32_t parity_en : 1;
      uint32_t even_par_sel : 1;
      uint32_t two_stop_bits : 1;
      uint32_t fifos_en : 1;
      uint32_t word_len : 2;
      uint32_t sticky_parity : 1;
      uint32_t reserved : 24;
   };

   // Ref: BCM2711 Arm Peripherals, Table 181., CR Register
   struct PACKED ALIGNED(4) CtlReg {
      uint32_t uart_en : 1;
      uint32_t reserved0 : 6;
      uint32_t loopback_en : 1;
      uint32_t tx_en : 1;
      uint32_t rx_en : 1;
      uint32_t reserved1 : 1;
      uint32_t rts : 1;
      uint32_t reserved2 : 2;
      uint32_t rts_en : 1;
      uint32_t cts_en : 1;
      uint32_t reserved3 : 16;
   };

   // Ref: BCM2711 Arm Peripherals, Table 182. IFLS Register
   struct PACKED ALIGNED(4) IFLSReg {
      uint32_t tx_fifo_level : 3;
      uint32_t rx_fifo_level : 3;
      uint32_t reserved : 26;
   };

   // Ref: BCM2711 Arm Peripherals
   //    Table 183. IMSC Register; Table 184. RIS Register
   //    Table 185. MIS Register; Table 186. ICR Register
   struct PACKED ALIGNED(4) IntReg {
      uint32_t reserved0 : 1;
      uint32_t cts : 1;
      uint32_t reserved1 : 2;
      uint32_t rx : 1;
      uint32_t tx : 1;
      uint32_t rx_timeout : 1;
      uint32_t frame_err : 1;
      uint32_t parity_err : 1;
      uint32_t break_err : 1;
      uint32_t overrun_err : 1;
      uint32_t reserved2 : 21;
   };

   // Ref: BCM2711 Arm Peripherals, Table 172., UART Registers
   template <uint64_t Base>
   struct UartReg {
      [[no_unique_address]] Register<Base, 0x00, DataReg> DR;
      [[no_unique_address]] Register<Base, 0x18, FlagReg> FR;
      [[no_unique_address]] Register<Base, 0x24, uint32_t> IBRD;
      [[no_unique_address]] Register<Base, 0x28, uint32_t> FBRD;
      [[no_unique_address]] Register<Base, 0x2C, LineCtlReg> LCRH;
      [[no_unique_address]] Register<Base, 0x30, CtlReg> CR;
      [[no_unique_address]] Register<Base, 0x34, IFLSReg> IFLS;
      [[no_unique_address]] Register<Base, 0x38, IntReg> IMSC;
      [[no_unique_address]] Register<Base, 0x3C, IntReg> RIS;
      [[no_unique_address]] Register<Base, 0x40, IntReg> MIS;
      [[no_unique_address]] Register<Base, 0x44, IntReg> ICR;
   };

}; // namespace platform::regs::uart
