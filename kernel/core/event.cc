#include "core/event.h"

#include <cxx/linked_list.h>
#include <cxx/units.h>
#include <user/syscalls.h>

#include "core/thread.h"
#include "platform/platform.h"

//===----------------------------------------------------------------------===//
// Private event mailboxes to keep track of the event state
//===----------------------------------------------------------------------===//

using namespace core::thread;
using user::syscalls::Event;

struct EventHandler {
   bool active;
   cxx::IntrusiveList<Thread> mailbox;
};

constexpr int MaxEventNum = (int)Event::TOTAL_EVENTS_COUNT;
static EventHandler event_handlers[MaxEventNum];
static const char* event_names[] = {"UPDATE_TIME", "INVALID_EVENT"};

//===----------------------------------------------------------------------===//
// Public event handling API
//===----------------------------------------------------------------------===//

void core::event::init() {
   for (int i = 0; i < MaxEventNum; i++) {
      event_handlers[i].active = false;
   }
}

Result<void> core::event::install(Thread* thread, Event event) {
   if ((int)event >= MaxEventNum) {
      libkernel::log(LL::ERROR, "Invalid event ID: %d\r\n", (int)event);
      return E::INVALID_ARGUMENT;
   }

   const char* event_name = event_names[cxx::min((int)event, MaxEventNum)];
   auto irq_id_r = platform::exception::get_irq_id_for(event);
   if (!irq_id_r) {
      libkernel::log(LL::DEBUG, "No IRQ ID implemented for event %s\r\n", event_name);
      return E::NOT_IMPLEMENTED;
   }

   auto irq_id = irq_id_r.unwrap();
   auto& handler = event_handlers[(int)event];
   platform::exception::install_irq(irq_id);

   switch (event) {
      case Event::UPDATE_TIME: {
         uint32_t current_time = platform::PeripheralMemoryMap.SysTimer.CLO.val();
         // Update timer. The size of a clock tick 10ms in CS452/652
         // We don't need to worry about C1 overflow because the result is the same to
         // the last 32 bits of the sum, and CLO only store the last 32 bits
         platform::PeripheralMemoryMap.SysTimer.C1.replace(current_time + KernelTickInterval);
         // Clear timer interrupt for C1
         platform::PeripheralMemoryMap.SysTimer.CS.replace(0x1 << 1);
      }
      default:
         break;
   }

   handler.active = true;
   handler.mailbox.push_back(thread);

   return E::OK;
}

Result<void> core::event::handle(Event event) {
   if ((int)event >= MaxEventNum) {
      libkernel::log(LL::ERROR, "Event #%d is out of bounds\r\n", (int)event);
      return E::INVALID_ARGUMENT;
   }

   const char* event_name = event_names[cxx::min((int)event, MaxEventNum)];
   auto& handler = event_handlers[(int)event];

   if (!handler.active) {
      libkernel::log(LL::ERROR, "Handler for event %s is not active: %d\r\n", event_name);
      return E::INVALID_ARGUMENT;
   }
   libkernel::log("Handling event %s\r\n", event_name);

   uint64_t ret_val = 0;
   switch (event) {
      case Event::UPDATE_TIME: {
         // Clear timer interrupt for C1
         platform::PeripheralMemoryMap.SysTimer.CS.replace(0x1 << 1);
         ret_val = platform::PeripheralMemoryMap.SysTimer.CLO.val();
         break;
      }
      default:
         libkernel::log(LL::ERROR, "Unhandled event ID: %d\r\n", (int)event);
         return E::NOT_IMPLEMENTED;
   }

   // Resume all threads waiting for this event
   while (!handler.mailbox.empty()) {
      Thread* thread = handler.mailbox.pop_front();
      thread->state = Thread::State::READY;
      thread->set_retcode(ret_val);
      add_back_to_ready_queue(thread);
   }

   // Schedule the next thread
   add_back_to_ready_queue(schedule());

   return E::OK;
}
