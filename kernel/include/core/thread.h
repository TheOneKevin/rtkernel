#pragma once

#include <libkernel/string.h>
#include <cxx/priority_queue.h>

namespace core::thread {

   using EntryFunction = void(*)();

   struct Thread : public cxx::IntrusivePQueueNode<Thread> {
      char name[32]; 
      int thread_id;
      void* stack_ptr;
      size_t stack_size;
      EntryFunction entry;

      Thread(const char* name, int thread_id, void* stack_ptr,
             size_t stack_size, EntryFunction entry, int priority);
      ~Thread() = default;
   };

   /**
    * @brief 
    * Priority queue for all active threads.
    */
   extern cxx::IntrusivePQueue<Thread> thread_pqueue;

} // namespace core::thread
