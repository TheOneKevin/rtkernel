#include <user/rpc.h>
#include <user/syscalls.h>

#include "platform/platform.h"
#include "services/interface.h"

using namespace user;

/**
 * @brief UART3 state machine to deal with Marklin's CTS
 */
enum class State {
   IDLE,
   BYTE_SENT,
   CTS_DOWN,
   CTS_UP,
};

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
      if (platform::PeripheralMemoryMap.UART3.FR->rx_fifo_empty) {
         user::syscalls::AwaitEvent(syscalls::Event::UART3_RX);
      }
      char ch = platform::PeripheralMemoryMap.UART3.DR->data;
      iod.invoke<IodNotify>(ch);
   }
}

static void uart3_tx(rpc::client& iod) {
   auto state = State::IDLE;
   while (true) {
      switch (state) {
         case State::IDLE: {
            auto ch = iod.invoke<IodNotify>('\0');
            platform::PeripheralMemoryMap.UART3.DR->data = ch;
            state = State::BYTE_SENT;
            break;
         }
         case State::BYTE_SENT: {
            user::syscalls::AwaitEvent(syscalls::Event::UART3_CTS);
            state = State::CTS_DOWN;
            break;
         }
         case State::CTS_DOWN: {
            user::syscalls::AwaitEvent(syscalls::Event::UART3_CTS);
            state = State::CTS_UP;
            break;
         }
         case State::CTS_UP: {
            if (platform::PeripheralMemoryMap.UART3.FR->tx_fifo_full)
               user::syscalls::AwaitEvent(syscalls::Event::UART3_TX);
            state = State::IDLE;
            break;
         }
      }
   }
}

static void ttl_notifier(tid_t clockd_id, rpc::client& iod) {
   rpc::client clockd{clockd_id};
   while (true) {
      clockd.invoke<Delay>(5);
      iod.invoke<IodNotify>('\0');
   }
}

void main() {
   auto parent = thread::get_parent_tid();
   rpc::client iod{parent};
   auto config = iod.invoke<GetIodConfig>();
   switch (config.type) {
      case IodConfig::Type::Rx:
         if (config.ch == 0)
            uart0_rx(iod);
         else
            uart3_rx(iod);
         break;
      case IodConfig::Type::Tx:
         if (config.ch == 0)
            uart0_tx(iod);
         else
            uart3_tx(iod);
         break;
      case IodConfig::Type::TtlNotifier:
         ttl_notifier(config.clockd, iod);
         break;
      default:
         break;
   }
}