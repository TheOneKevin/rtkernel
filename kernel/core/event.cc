#include "core/event.h"
#include "core/thread.h"
#include "cxx/linked_list.h"
#include "platform/exception.h"
#include "user/syscalls.h"

//===----------------------------------------------------------------------===//
// Private event mailboxes to keep track of the event state
//===----------------------------------------------------------------------===//

struct Event {
   bool active;
   cxx::IntrusiveList<core::thread::Thread> mailbox;
};

static Event event_handlers[(unsigned) user::syscalls::Event::TOTAL_EVENTS_COUNT];

//===----------------------------------------------------------------------===//
// Public event handling API
//===----------------------------------------------------------------------===//

void core::event::init() {
   (void) event_handlers;
   // for(...) event_handlers[i] = { active=false, mailbox=... }
}

void core::event::install(core::thread::Thread*, user::syscalls::Event) {
   // ...
   // platform::exception::install_irq(...)
}

void core::event::handle(user::syscalls::Event, uint64_t) {
   // assert(event < max)
   // assert(event_handlers[event].active)
   /* ... */

   // process the given data maybe?

   // handler = event_handlers[event]
   // for each handler.mailbox, set the thread return code to data
   // and place the thread back into the queue

   // be careful if cur_thread is in the handlers?
}
