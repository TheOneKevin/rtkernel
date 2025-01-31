#pragma once

#include <stdint.h>

#include "platform/register.h"

namespace platform::regs::uart {

   // Ref: BCM2711 Arm Peripherals, Table 173., DR Register
   struct PACKED DataReg {
      uint8_t data : 8;
      uint8_t framing_error : 1;
      uint8_t parity_error : 1;
      uint8_t break_error : 1;
      uint8_t overrun_error : 1;
      uint32_t reserved : 20;
   };

   // Ref: BCM2711 Arm Peripherals, Table 175., FR Register
   struct PACKED FlagReg {
      uint8_t cts : 1;
      uint8_t reserved0 : 2;
      uint8_t busy : 1;
      uint8_t rx_fifo_empty : 1;
      uint8_t tx_fifo_full : 1;
      uint8_t rx_fifo_full : 1;
      uint8_t tx_fifo_empty : 1;
      uint32_t reserved1 : 24;
   };

   // Ref: BCM2711 Arm Peripherals, Table 179., LCRH Register
   struct PACKED LineCtlReg {
      uint8_t send_brk : 1;
      uint8_t parity_en : 1;
      uint8_t even_par_sel : 1;
      uint8_t two_stop_bits : 1;
      uint8_t fifos_en : 1;
      uint8_t word_len : 2;
      uint8_t sticky_parity : 1;
      uint32_t reserved : 24;
   };

   // Ref: BCM2711 Arm Peripherals, Table 181., CR Register
   struct PACKED CtlReg {
      uint8_t uart_en : 1;
      uint8_t reserved0 : 6;
      uint8_t loopback_en : 1;
      uint8_t tx_en : 1;
      uint8_t rx_en : 1;
      uint8_t reserved1 : 1;
      uint8_t rts : 1;
      uint8_t reserved2 : 2;
      uint8_t rts_en : 1;
      uint8_t cts_en : 1;
      uint16_t reserved3 : 16;
   };

   // Ref: BCM2711 Arm Peripherals, Table 172., UART Registers
   template <uint64_t Base>
   struct UartReg {
      [[no_unique_address]] Register<Base, 0, DataReg> DR;
      [[no_unique_address]] Register<Base, 0x18, FlagReg> FR;
      [[no_unique_address]] Register<Base, 0x24, uint32_t> IBRD;
      [[no_unique_address]] Register<Base, 0x28, uint32_t> FBRD;
      [[no_unique_address]] Register<Base, 0x2c, LineCtlReg> LCRH;
      [[no_unique_address]] Register<Base, 0x30, CtlReg> CR;
   };

}; // namespace platform::regs::uart
