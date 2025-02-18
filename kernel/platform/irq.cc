#include "core/event.h"
#include "platform/exception.h"
#include "platform/platform.h"

using user::syscalls::Event;
using namespace platform::exception;

static Result<void> handle_event(IrqID irq_id) {
   Event event = Event::TOTAL_EVENTS_COUNT;

   switch (irq_id) {
      case IrqID::TIMER_C1:
         event = Event::UPDATE_TIME;
         break;
      default:
         break;
   }

   return core::event::handle(event);
}

Result<IrqID> platform::exception::get_irq_id_for(Event event) {
   switch (event) {
      case Event::UPDATE_TIME:
         return IrqID::TIMER_C1;
      default:
         return E::INVALID;
   }
}

void platform::exception::setup_gic() {
   // Enable the interrupt for GIC
   platform::PeripheralMemoryMap.GICD.CTLR.replace(1);
   platform::PeripheralMemoryMap.GICC.CTLR.replace(1);
   // Allow interrupts of all priorities to pass through the CPU interface
   platform::PeripheralMemoryMap.GICC.PMR.replace(0xFF);
}

void platform::exception::install_irq(IrqID irq_id) {
   uint32_t irq_id_val = static_cast<uint32_t>(irq_id);

   switch (irq_id) {
      // FIXME(frank): This is kind of hard-coded since we only have 2 IRQs, but it's fine for now.
      // Different IRQs should use different registers
      case IrqID::TIMER_C1: {
         // Eable in GIC
         uint32_t isenable_offset = irq_id_val % 32;
         uint32_t isenable_val = platform::PeripheralMemoryMap.GICD.ISENABLER3.val();
         // Write directly
         isenable_val |= (0x01 << isenable_offset);
         platform::PeripheralMemoryMap.GICD.ISENABLER3.replace(isenable_val);
         // Set the target CPU to CPU0
         uint32_t itargets_offset = (irq_id_val % 4) * 8;
         uint32_t itargets_val = platform::PeripheralMemoryMap.GICD.ITARGETSR24.val();
         // Clear and write
         itargets_val &= ~(0xff << itargets_offset);
         itargets_val |= (0x01 << itargets_offset);
         platform::PeripheralMemoryMap.GICD.ITARGETSR24.replace(itargets_val);
      }
      default:
         break;
   }
}

extern "C" void cpp_lower_irq_exc_handler(Frame* frame) {
   // This will change GIC from pending to active
   uint64_t iar_val = platform::PeripheralMemoryMap.GICC.IAR.val();
   uint32_t irq_id = cxx::bits<9, 0>(iar_val);
   core::thread::save_thread_state(frame);
   if (handle_event(static_cast<IrqID>(irq_id))) {
      // End of interrupt, change GIC from active (active + pending) to inactive (pending)
      platform::PeripheralMemoryMap.GICC.EOIR.replace(irq_id);
      core::thread::schedule();
      core::thread::restore_thread_state(frame);
      return;
   }
   handle_error(frame, 9);
}