#include <user/syscalls.h>

#include "core/constants.h"
#include "core/event.h"
#include "core/thread.h"
#include "libkernel/print.h"
#include "libkernel/status.h"
#include "platform/exception.h"
#include "platform/platform.h"

using namespace platform::exception;
using platform::PeripheralMemoryMap;
using platform::regs::uart::UartReg;
using user::syscalls::Event;

//===----------------------------------------------------------------------===//
// Static helper functions implementation
//===----------------------------------------------------------------------===//

static void setup_irq(IrqID irq_id) {
   int irq_id_val = static_cast<int>(irq_id);
   // Set IsEnable in GIC
   PeripheralMemoryMap.GICD.ISENABLER.update_irq_field(irq_id_val, 1);
   // Set the target CPU to CPU0
   PeripheralMemoryMap.GICD.ITARGETSR.update_irq_field(irq_id_val, 1);
   // Set the interrupt configuration to level-sensitive
   // Need to keep the 2nd bit for each IRQ field since it is reserved
   uint32_t icfg_val = PeripheralMemoryMap.GICD.ICFGR.read_irq_field(irq_id_val);
   PeripheralMemoryMap.GICD.ICFGR.update_irq_field(irq_id_val, (icfg_val | 0b10));
}

static inline E merge_status(E status, E other) {
   if (status == E::OK) {
      return other == E::NO_OPERATION ? status : other;
   } else if (status == E::NO_OPERATION) {
      return other;
   } else {
      return E::INVALID;
   }
}

//===----------------------------------------------------------------------===//
// Public exception API
//===----------------------------------------------------------------------===//

void platform::exception::setup_gic() {
   // Setup IRQs before enabling interrupts
   setup_irq(IrqID::TIMER_C1);
   setup_irq(IrqID::UART);
   // Enable the interrupt for GIC
   PeripheralMemoryMap.GICD.CTLR.replace(1);
   PeripheralMemoryMap.GICC.CTLR.replace(1);
   // Allow interrupts of all priorities to pass through the CPU interface
   PeripheralMemoryMap.GICC.PMR.replace(0xFF);
}

Result<IrqID> platform::exception::install_irq(Event event) {
   IrqID irq_id;
   switch (event) {
      case Event::UPDATE_TIME:
         // Use TIMER_C1 for Event::UPDATE_TIME
         irq_id = IrqID::TIMER_C1;
         // Set the timer to alarm after one kernel tick.
         // C1 overflow is safe since CLO stores only the lower 32 bits, equaling to the
         // real sum's last 32 bits.
         PeripheralMemoryMap.SysTimer.C1.replace(PeripheralMemoryMap.SysTimer.CLO.val() +
                                                 core::KernelTickInterval);
         break;
      case Event::UART0_CTS:
         // Use IrqID::UART for Event::UART0_CTS
         irq_id = IrqID::UART;
         // Enable UART0 clear to send interrupt
         PeripheralMemoryMap.UART0.ICR->cts = 1;
         PeripheralMemoryMap.UART0.IMSC->cts = 1;
         break;
      case Event::UART0_RX:
         // Use IrqID::UART for Event::UART0_RX
         irq_id = IrqID::UART;
         // Enable UART0 receive interrupt
         PeripheralMemoryMap.UART0.ICR->rx = 1;
         PeripheralMemoryMap.UART0.IMSC->rx = 1;
         // Enable UART0 receive timeout interrupt
         PeripheralMemoryMap.UART0.ICR->rx_timeout = 1;
         PeripheralMemoryMap.UART0.IMSC->rx_timeout = 1;
         break;
      case Event::UART0_TX:
         // Use IrqID::UART for Event::UART0_TX
         irq_id = IrqID::UART;
         // Enable UART0 transmit interrupt
         PeripheralMemoryMap.UART0.ICR->tx = 1;
         PeripheralMemoryMap.UART0.IMSC->tx = 1;
         break;
      case Event::UART3_CTS:
         // Use IrqID::UART for Event::UART3_CTS
         irq_id = IrqID::UART;
         // Enable UART3 clear to send interrupt
         PeripheralMemoryMap.UART3.ICR->cts = 1;
         PeripheralMemoryMap.UART3.IMSC->cts = 1;
         break;
      case Event::UART3_RX:
         // Use IrqID::UART for Event::UART3_RX
         irq_id = IrqID::UART;
         // Enable UART3 receive interrupt
         PeripheralMemoryMap.UART3.ICR->rx = 1;
         PeripheralMemoryMap.UART3.IMSC->rx = 1;
         // Enable UART3 receive timeout interrupt
         PeripheralMemoryMap.UART3.ICR->rx_timeout = 1;
         PeripheralMemoryMap.UART3.IMSC->rx_timeout = 1;
         break;
      case Event::UART3_TX:
         // Use IrqID::UART for Event::UART3_TX
         irq_id = IrqID::UART;
         // Enable UART3 transmit interrupt
         PeripheralMemoryMap.UART3.ICR->tx = 1;
         PeripheralMemoryMap.UART3.IMSC->tx = 1;
         break;
      default:
         return E::NOT_IMPLEMENTED;
   }
   return irq_id;
}

//===----------------------------------------------------------------------===//
// Specific IRQ handler functions, handle_*()
//===----------------------------------------------------------------------===//

template <uint64_t B>
static Result<void> handle_uart_event(UartReg<B>& reg, Event cts, Event rx, Event tx) {
   auto status = E::NO_OPERATION;
   if (reg.MIS->cts) {
      // ACK and disable
      reg.ICR->cts = 1;
      auto r = core::event::handle(cts, 0);
      status = merge_status(status, r.status());
   }
   if (reg.MIS->rx) {
      // ACK and disable
      reg.ICR->rx = 1;
      reg.IMSC->rx = 0;
      auto r = core::event::handle(rx, 0);
      status = merge_status(status, r.status());
   }
   if (reg.MIS->rx_timeout) {
      // ACK and disable
      reg.ICR->rx_timeout = 1;
      reg.IMSC->rx_timeout = 0;
      auto r = core::event::handle(rx, 0);
      status = merge_status(status, r.status());
   }
   if (reg.MIS->tx) {
      // ACK and disable
      reg.ICR->tx = 1;
      reg.IMSC->tx = 0;
      auto r = core::event::handle(tx, 0);
      status = merge_status(status, r.status());
   }
   if (reg.MIS->frame_err) {
      libkernel::log(LL::DEBUG, "Frame error IRQ is not implemented\r\n");
   }
   if (reg.MIS->parity_err) {
      libkernel::log(LL::DEBUG, "Parity error IRQ is not implemented\r\n");
   }
   if (reg.MIS->break_err) {
      libkernel::log(LL::DEBUG, "Break error IRQ is not implemented\r\n");
   }
   if (reg.MIS->overrun_err) {
      libkernel::log(LL::DEBUG, "Overrun error IRQ is not implemented\r\n");
   }
   return status;
}

static Result<void> handle_event(uint32_t irq_id_val) {
   // Always ACK the interrupt, regardless of an event handler is installed
   PeripheralMemoryMap.GICC.EOIR.replace(irq_id_val);
   // ACK to the device and handle the event
   switch (static_cast<IrqID>(irq_id_val)) {
      case IrqID::TIMER_C1: {
         // ACK the timer interrupt
         PeripheralMemoryMap.SysTimer.CS.replace(0x1 << 1);
         // Then handle the corresponding event
         uint64_t curr_time = PeripheralMemoryMap.SysTimer.CLO.val();
         return core::event::handle(Event::UPDATE_TIME, curr_time);
      }
      case IrqID::UART: {
         auto status = E::NO_OPERATION;
         auto r0 = handle_uart_event( //
               PeripheralMemoryMap.UART0, Event::UART0_CTS, Event::UART0_RX, Event::UART0_TX);
         status = merge_status(status, r0.status());
         auto r3 = handle_uart_event( //
               PeripheralMemoryMap.UART3, Event::UART3_CTS, Event::UART3_RX, Event::UART3_TX);
         status = merge_status(status, r3.status());
         return status;
      }
      default:
         return E::INVALID;
   }
}

//===----------------------------------------------------------------------===//
// Extern "C" IRQ handler (referenced in assembly)
//===----------------------------------------------------------------------===//

extern "C" void cpp_lower_irq_exc_handler(Frame* frame) {
   // This will change GIC from pending to active
   uint64_t iar_val = platform::PeripheralMemoryMap.GICC.IAR.val();
   uint32_t irq_id = cxx::bits<9, 0>(iar_val);
   libkernel::log(LL::EVENT, "IRQ ID 0x%llX\r\n", irq_id);
   core::thread::save_thread_state(frame);
   auto status = handle_event(irq_id).status();
   if (status == E::OK) {
      core::thread::schedule();
      core::thread::restore_thread_state(frame);
   } else if (status == E::NO_OPERATION) {
      core::thread::restore_thread_state(frame);
   } else {
      handle_error(frame, 9);
   }
}