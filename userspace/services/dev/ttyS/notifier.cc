#include <user/rpc.h>
#include <user/services.h>
#include <user/thread.h>

#include <cassert>
#include <stdexcept>

#include "common.h"
#include "platform/platform.h"

using namespace user;
using namespace rpc_wrapper::io;

/// @brief UART3 state machine to deal with Marklin's CTS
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
      iod.invoke<_::RxNotify>(ch);
   }
}

static void uart0_tx(rpc::client& iod) {
   while (true) {
      auto msg = iod.invoke<_::TxNotify>();
      for (size_t i = 0; i < msg.size(); i++) {
         if (platform::PeripheralMemoryMap.UART0.FR->tx_fifo_full) {
            syscalls::AwaitEvent(syscalls::Event::UART0_TX);
         }
         platform::PeripheralMemoryMap.UART0.DR->data = msg.data()[i];
      }
   }
}

static void uart3_rx(rpc::client& iod) {
   while (true) {
      if (platform::PeripheralMemoryMap.UART3.FR->rx_fifo_empty) {
         user::syscalls::AwaitEvent(syscalls::Event::UART3_RX);
      }
      char ch = platform::PeripheralMemoryMap.UART3.DR->data;
      iod.invoke<_::RxNotify>(ch);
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

static void uart3_tx(rpc::client& iod) {
   while (true) {
      auto msg = iod.invoke<_::TxNotify>();
      for (size_t i = 0; i < msg.size(); i++) {
         uart3_send_char(msg.data()[i]);
      }
   }
}

static void ttl_notifier(rpc::client& iod) {
   auto& client = services::who_is("/dev/rtc");
   while (true) {
      client.invoke<rpc_wrapper::clock::Delay>(5);
      iod.invoke<rpc_wrapper::io::_::TtlNotify>();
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
            uart0_rx(iod);
         } else if (config.channel == 3) {
            uart3_rx(iod);
         }
         break;
      case _::Config::Type::TxNotifier:
         if (config.channel == 0) {
            uart0_tx(iod);
         } else if (config.channel == 3) {
            uart3_tx(iod);
         }
         break;
      default:
         throw std::runtime_error{"Invalid I/O notifier configuration"};
         break;
   }
   throw std::runtime_error{"I/O notifier reached end of main"};
}
