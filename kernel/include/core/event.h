#pragma once

#include "core/thread.h"
#include "user/syscalls.h"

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
}