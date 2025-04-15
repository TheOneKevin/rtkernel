#include "platform/platform.h"
#include "platform/uart.h"

platform::regs::MemoryMap platform::PeripheralMemoryMap;

void platform::init_uart0() {
   // 1. Disable the UART
   PeripheralMemoryMap.UART0.CR->uart_en = 0;
   // 2. Set the baud rate to ~115246.09844
   PeripheralMemoryMap.UART0.IBRD.replace(26);
   PeripheralMemoryMap.UART0.FBRD.replace(2);
   // 3. Set the line control: 8 bit, no parity, 1 stop bit, FIFOs enabled
   PeripheralMemoryMap.UART0.LCRH->two_stop_bits = 0;
   PeripheralMemoryMap.UART0.LCRH->parity_en = 0;
   PeripheralMemoryMap.UART0.LCRH->word_len = 0b11;
   PeripheralMemoryMap.UART0.LCRH->fifos_en = 1;
   // 4. Enable the UART controller
   PeripheralMemoryMap.UART0.CR->rx_en = 1;
   PeripheralMemoryMap.UART0.CR->tx_en = 1;
   PeripheralMemoryMap.UART0.CR->uart_en = 1;
}

void platform::init_uart3() {
   // 1. Disable the UART
   PeripheralMemoryMap.UART3.CR->uart_en = 0;
   // 2. Set the baud rate to 2400
#ifdef ENABLE_UART3_DEBUG
   PeripheralMemoryMap.UART3.IBRD.replace(26);
   PeripheralMemoryMap.UART3.FBRD.replace(2);
#else
   PeripheralMemoryMap.UART3.IBRD.replace(1250);
   PeripheralMemoryMap.UART3.FBRD.replace(0);
#endif
   // 3. Set the line control: 8 bit, no parity, 2 stop bits, FIFOs disabled
#ifdef ENABLE_UART3_DEBUG
   PeripheralMemoryMap.UART3.LCRH->two_stop_bits = 0;
#else
   PeripheralMemoryMap.UART3.LCRH->two_stop_bits = 1;
#endif
   PeripheralMemoryMap.UART3.LCRH->parity_en = 0;
   PeripheralMemoryMap.UART3.LCRH->word_len = 0b11;
   PeripheralMemoryMap.UART3.LCRH->fifos_en = 0;
   // 4. Enable the UART controller
   PeripheralMemoryMap.UART3.CR->rx_en = 1;
   PeripheralMemoryMap.UART3.CR->tx_en = 1;
   PeripheralMemoryMap.UART3.CR->uart_en = 1;
   PeripheralMemoryMap.UART3.CR->cts_en = 1;
}
