#pragma once

#include "user/syscalls.h"
#include "core/thread.h"

namespace core::event {

   void init();

   /**
    * @brief Install a thread to listen to a specific event.
    * This will activate the handler and place the thread into the queue.
    * 
    * @param who The thread that wants to listen to the event
    * @param event The event ID to listen to
    */
   Result<void> install(core::thread::Thread* who, user::syscalls::Event event);

   /**
    * @brief Run the handler for the specified event. Can optionally pass
    * 64-bits of data to the handler.
    * 
    * @param event The known Event ID for the event
    */
   Result<void> handle(user::syscalls::Event event);
}