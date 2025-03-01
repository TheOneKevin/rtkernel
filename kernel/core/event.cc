#include "core/event.h"

#include <cxx/linked_list.h>
#include <cxx/units.h>
#include <libkernel/print.h>
#include <user/syscalls.h>

#include "core/slab.h"
#include "core/thread.h"
#include "platform/exception.h"

//===----------------------------------------------------------------------===//
// Private event mailboxes to keep track of the event state
//===----------------------------------------------------------------------===//

using namespace core::thread;
using user::syscalls::Event;

struct DeferredEvent : cxx::IntrusiveListNode<DeferredEvent> {
   int64_t data;
};

struct EventHandler {
   /// @brief Does the event allow deferring?
   bool allow_defer = false;
   /// @brief Does the event carry data?
   bool has_data = true;
   /// @brief Num of deferred events. Valid when `allow_defer && !has_data`.
   size_t n_deferred = 0;
   /// @brief Queue of deferred events. Valid when `allow_defer && has_data`.
   cxx::IntrusiveList<DeferredEvent> queue{};
   /// @brief Queue of threads waiting on this event.
   cxx::IntrusiveList<Thread> mailbox{};
};

constexpr auto MaxEventNum = (int)Event::LAST_MEMBER;
static EventHandler event_handlers[MaxEventNum];
static size_t n_waiting_threads;

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

/**
 * @brief Handles any deferred events in the given `handler`. Will return
 * true if a deferred event is handled (thus `thread` doesn't need to be
 * enqueued) and false otherwise.
 */
static bool try_handle_deferred(EventHandler& handler, Thread* thread) {
   if (!handler.allow_defer) return false;
   if (handler.has_data && !handler.queue.empty()) {
      auto event = handler.queue.pop_back();
      thread->set_retcode(event->data);
      core::slab::free(event);
      return true;
   } else if (!handler.has_data && handler.n_deferred) {
      handler.n_deferred--;
      thread->set_retcode(0);
      return true;
   }
   return false;
}

//===----------------------------------------------------------------------===//
// Public event handling API
//===----------------------------------------------------------------------===//

void core::event::init() {
   // Initialize the event handlers
   for (int i = 0; i < MaxEventNum; i++) {
      event_handlers[i] = EventHandler{};
   }
   // Configure event-specific things
   event_handlers[(int)Event::UART3_CTS].allow_defer = true;
   event_handlers[(int)Event::UART3_CTS].has_data = false;
   // No threads waiting
   n_waiting_threads = 0;
}

Result<void> core::event::install(uint32_t event_id, Thread* thread) {
   // 1. Check if the event is legal
   if (event_id >= MaxEventNum) {
      libkernel::log(LL::ERROR, "Invalid event ID: %u\r\n", event_id);
      return E::INVALID_ARGUMENT;
   }
   // 2. Tell the IRQ controller to register the event
   auto event = static_cast<Event>(event_id);
   auto irq_id_r = platform::exception::install_irq(event);
   if (!irq_id_r) {
      libkernel::log(LL::ERROR, "No IRQ ID implemented for event %s\r\n",
                     Event_to_string(event, "Unknown Event"));
      return E::NOT_IMPLEMENTED;
   }
   // 3. Decide whether to enqueue the thread or handle an event
   auto& handler = event_handlers[event_id];
   if (!try_handle_deferred(handler, thread)) {
      thread->remove_from_scheduler();
      handler.mailbox.push_back(thread);
      n_waiting_threads++;
   }
   return E::OK;
}

Result<void> core::event::handle(Event event, uint64_t data) {
   // 1. Check if event is legal
   if ((int)event >= MaxEventNum) {
      libkernel::log(LL::ERROR, "Event #%d is out of bounds\r\n", (int)event);
      return E::INVALID_ARGUMENT;
   }

   // 2. Log that this event is triggered
   const auto event_id = static_cast<uint32_t>(event);
   auto& handler = event_handlers[event_id];
   libkernel::log(LL::EVENT, "Handling event %s\r\n", Event_to_string(event, "Unknown Event"));

   // 3. Resume all threads waiting for this event
   bool did_restore_thread = false;
   while (!handler.mailbox.empty()) {
      Thread* thread = handler.mailbox.pop_front();
      thread->state = Thread::State::READY;
      thread->set_retcode(data);
      thread->add_to_scheduler();
      did_restore_thread = true;
      n_waiting_threads--;
   }

   // 4. If no threads are waiting, and we can defer the event, then defer it.
   if (!did_restore_thread && handler.allow_defer) {
      if (handler.has_data) {
         return E::NOT_IMPLEMENTED;
      } else {
         handler.n_deferred++;
      }
   }

   return did_restore_thread ? E::OK : E::NO_OPERATION;
}

bool core::event::queues_empty() { return n_waiting_threads == 0; }

void core::event::dump(LL ll) {
   for (int i = 0; i < MaxEventNum; i++) {
      auto& handler = event_handlers[i];
      const auto n_defer = handler.allow_defer ? handler.n_deferred : handler.queue.size();
      libkernel::log(ll, "[%s] has %lld threads waiting and %lld deferred events\r\n",
                     user::syscalls::Event_to_string(static_cast<Event>(i), "Unknown"),
                     handler.mailbox.empty() ? 0LL : 1LL, n_defer);
   }
}
