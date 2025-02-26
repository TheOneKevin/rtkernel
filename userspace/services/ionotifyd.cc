#include <user/rpc.h>
#include <user/syscalls.h>

#include "platform/platform.h"
#include "services/interface.h"

using namespace user;

static void uart0_rx(rpc::client& iod) {
   while (true) {
      if (platform::PeripheralMemoryMap.UART0.FR->rx_fifo_empty) {
         user::syscalls::AwaitEvent(syscalls::Event::UART0_RX);
      }
      char ch = platform::PeripheralMemoryMap.UART0.DR->data;
      iod.invoke<IodNotify>(ch);
   }
}

static void uart0_tx(rpc::client& iod) {
   while (true) {
      auto ch = iod.invoke<IodNotify>('\0');
      if (platform::PeripheralMemoryMap.UART0.FR->tx_fifo_full) {
         syscalls::AwaitEvent(syscalls::Event::UART0_TX);
      }
      platform::PeripheralMemoryMap.UART0.DR->data = ch;
   }
}

static void uart3_rx(rpc::client& iod) {
   while (true) {
      (void)iod;
   }
}

static void uart3_tx(rpc::client& iod) {
   while (true) {
      (void)iod;
   }
}

void main() {
   auto parent = thread::get_parent_tid();
   rpc::client iod{parent};
   auto config = iod.invoke<GetIodConfig>();
   if (config.ch == 0) {
      if (config.is_tx)
         uart0_tx(iod);
      else
         uart0_rx(iod);
   } else if (config.ch == 3) {
      if (config.is_tx)
         uart3_tx(iod);
      else
         uart3_rx(iod);
   }
}