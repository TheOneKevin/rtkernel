#pragma once

#include <libkernel/status.h>

#include "user/syscalls.h"

namespace core::thread {
   struct Thread;
}

namespace core::event {

   void init();

   /**
    * @brief Install a thread to listen to a specific event.
    *
    * @param event_id The event ID to listen to
    * @param who The thread that wants to listen to the event
    */
   Result<void> install(uint32_t event_id, core::thread::Thread* who);

   /**
    * @brief Run the handler for the specified event.
    *
    * @param event_id The known Event ID for the event
    * @param data The data associated with the event
    */
   Result<void> handle(user::syscalls::Event, uint64_t data);

   /**
    * @brief Returns true if ALL of the event queues are empty
    */
   bool queues_empty();

   /**
    * @brief Dump all the event queues into the given log channel.
    */
   void dump(LL);
} // namespace core::event