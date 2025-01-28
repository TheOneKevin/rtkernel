#include "platform/exception.h"
#include "platform/legacy_platform.h"
#include "platform/platform.h"
#include "platform/uart.h"

platform::regs::MemoryMap platform::PeripheralMemoryMap;

void platform::init_uart0() {
   using namespace platform;
   // 1. Disable the UART
   PeripheralMemoryMap.UART0.CR->uart_en = 0;
   // 2. Set the baud rate to ~115246.09844
   PeripheralMemoryMap.UART0.IBRD.replace(26);
   PeripheralMemoryMap.UART0.FBRD.replace(2);
   // 3. Set the line control: 8 bit, no parity, 1 stop bits, FIFOs enabled
   PeripheralMemoryMap.UART0.LCRH->two_stop_bits = 0;
   PeripheralMemoryMap.UART0.LCRH->parity_en = 0;
   PeripheralMemoryMap.UART0.LCRH->word_len = 0b11;
   PeripheralMemoryMap.UART0.LCRH->fifos_en = 1;
   // 4. Enable the UART controller
   PeripheralMemoryMap.UART0.CR->uart_en = 1;
   PeripheralMemoryMap.UART0.CR->rx_en = 1;
   PeripheralMemoryMap.UART0.CR->tx_en = 1;
}

void platform::init() {
   // Initialize the UART output port
   // init_uart0();
   platform::legacy::gpio_init();
   platform::legacy::uart_config_and_enable(1);
   // Initialize the exception handling
   platform::exception::init();
}
