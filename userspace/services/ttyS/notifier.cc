#include <cxx/circular_fifo.h>
#include <user/rpc.h>
#include <user/services.h>
#include <user/thread.h>

#include <cassert>
#include <stdexcept>

#include "common.h"
#include "core/constants.h"
#include "platform/platform.h"
#include "rpc_wrapper/interface.h"
#include "user/syscalls.h"

using namespace user;
using namespace rpc_wrapper::io;
template <uint64_t Base>
using UartReg = platform::regs::uart::UartReg<Base>;

/// @brief UART3 state machine to deal with Marklin's CTS
enum class State {
   IDLE,
   BYTE_SENT,
   CTS_DOWN,
   CTS_UP,
};

static us_t fast_time() {
   uint64_t t = platform::PeripheralMemoryMap.SysTimer.CHI.val();
   t <<= 32;
   t |= platform::PeripheralMemoryMap.SysTimer.CLO.val();
   return us_t{t};
}

template <uint64_t Base>
static bool wait_for_rx(UartReg<Base> reg, us_t timeout) {
   const auto start = fast_time();
   auto now = start;
   while (now - start < timeout) {
      if (reg.FR->rx_fifo_empty) {
         now = fast_time();
      } else {
         return true;
      }
   }
   return false;
}

template <uint64_t Base>
static bool uartX_rx(UartReg<Base> reg, Event rx_event, us_t timeout, rpc::client& iod) {
   RxPacket rx_packet{};
   rx_packet.resize(0);
   while (true) {
      if (rx_packet.full()) {
         // If the packet is full, flush it immediately
         iod.invoke<io::RxNotify>(rx_packet);
         rx_packet.resize(0);
      } else if (wait_for_rx(reg, timeout)) {
         // Wait for data to come in, if there is data, then append to buffer
         char ch = reg.DR->data;
         rx_packet.append(ch);
      } else {
         // Otherwise, we timed out, so flush the buffer and park ourselves
         iod.invoke<io::RxNotify>(rx_packet);
         rx_packet.resize(0);
         // This is a possibly long wait
         syscalls::AwaitEvent(rx_event);
      }
   }
}

template <uint64_t Base>
static void uartX_tx(UartReg<Base> reg, Event tx_event, rpc::client& iod) {
   while (true) {
      auto msg = iod.invoke<io::TxNotify>();
      for (size_t i = 0; i < msg.size(); i++) {
         if (reg.FR->tx_fifo_full) {
            syscalls::AwaitEvent(tx_event);
         }
         reg.DR->data = msg.data()[i];
      }
   }
}

static void qemu_uart3_rx(rpc::client& iod) {
   RxPacket rx_packet{};
   rx_packet.resize(0);
   while (true) {
      if (rx_packet.full()) {
         // If the packet is full, flush it immediately
         iod.invoke<io::RxNotify>(rx_packet);
         rx_packet.resize(0);
      } else if (wait_for_rx(platform::PeripheralMemoryMap.UART3, 20_ms)) {
         // Wait for data to come in, if there is data, then append to buffer
         char ch = platform::PeripheralMemoryMap.UART3.DR->data;
         rx_packet.append(ch);
      } else {
         // Otherwise, we timed out, so flush the buffer and park ourselves
         iod.invoke<io::RxNotify>(rx_packet);
         rx_packet.resize(0);
         // This is a possibly long wait
         user::services::delay(5_ticks);
      }
   }
}

static void qemu_uart3_tx(rpc::client& iod) {
   while (true) {
      auto msg = iod.invoke<io::TxNotify>();
      for (size_t i = 0; i < msg.size(); i++) {
         if (platform::PeripheralMemoryMap.UART3.FR->tx_fifo_full) {
            user::services::delay(1_ticks);
         }
         platform::PeripheralMemoryMap.UART3.DR->data = msg.data()[i];
      }
   }
}

static void uart3_send_char(char c) {
   auto state = State::IDLE;
   // 1. Send the byte and transition to the BYTE_SENT state
   platform::PeripheralMemoryMap.UART3.DR->data = c;
   state = State::BYTE_SENT;
   // 2. Run the state machine until we return back to IDLE, then exit
   while (true) {
      switch (state) {
         case State::IDLE: {
            return;
         }
         case State::BYTE_SENT: {
            user::syscalls::AwaitEvent(Event::UART3_CTS);
            state = State::CTS_DOWN;
            break;
         }
         case State::CTS_DOWN: {
            user::syscalls::AwaitEvent(Event::UART3_CTS);
            state = State::CTS_UP;
            break;
         }
         case State::CTS_UP: {
            if (platform::PeripheralMemoryMap.UART3.FR->tx_fifo_full)
               user::syscalls::AwaitEvent(Event::UART3_TX);
            state = State::IDLE;
            break;
         }
      }
   }
}

static void uart3_tx(rpc::client& iod) {
   while (true) {
      auto msg = iod.invoke<io::TxNotify>();
      for (size_t i = 0; i < msg.size(); i++) {
         uart3_send_char(msg.data()[i]);
      }
   }
}

static void ttl_notifier(rpc::client& iod) {
   auto& client = services::who_is("/dev/rtc");
   while (true) {
      client.invoke<rpc_wrapper::clock::Delay>(TtlInterval);
      iod.invoke<io::TtlNotify>();
   }
}

void io::notifier_main(Config config) {
   rpc::client iod{thread::get_parent_tid()};
   switch (config.type) {
      case _::Config::Type::TtlNotifier:
         ttl_notifier(iod);
         break;
      case _::Config::Type::RxNotifier:
         if (config.channel == 0) {
            uartX_rx(platform::PeripheralMemoryMap.UART0, Event::UART0_RX, 100_ms, iod);
         } else if (config.channel == 3) {
#ifdef ENABLE_QEMU
            qemu_uart3_rx(iod);
#else
            uartX_rx(platform::PeripheralMemoryMap.UART3, Event::UART3_RX, 10_ms, iod);
#endif
         }
         break;
      case _::Config::Type::TxNotifier:
         if (config.channel == 0) {
            uartX_tx(platform::PeripheralMemoryMap.UART0, Event::UART0_TX, iod);
         } else if (config.channel == 3) {
#if defined(ENABLE_QEMU)
            qemu_uart3_tx(iod);
#elif defined(ENABLE_UART3_CTS)
            uart3_tx(iod);
#else
            uartX_tx(platform::PeripheralMemoryMap.UART3, Event::UART3_TX, iod);
#endif
         }
         break;
      default:
         throw std::runtime_error{"Invalid I/O notifier configuration"};
         break;
   }
   throw std::runtime_error{"I/O notifier reached end of main"};
}
