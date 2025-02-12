#pragma once

#include "user/syscalls.h"
#include "core/thread.h"

namespace core::event {

   void init();

   /**
    * @brief The thread `who` requests to listen to the given event.
    * This will activate the handler and place the thread into the queue.
    */
   void install(core::thread::Thread* who, user::syscalls::Event event);

   /**
    * @brief Run the handler for the specified event. Can optionally pass
    * 64-bits of data to the handler.
    * 
    * @param event The known Event ID for the event
    * @param data Some data to pass to the event handler
    */
   void handle(user::syscalls::Event event, uint64_t data);
}