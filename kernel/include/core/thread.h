#pragma once

#include <cxx/string.h>
#include <cxx/priority_queue.h>
#include "platform/exception.h"

namespace core::thread {

   using ExceptionFrame = platform::exception::ExceptionFrame;
   using EntryFunction = void(*)();

   enum State {
      NEW = 0,
      CONTINUE
   };

   struct Thread : public cxx::IntrusivePQueueNode<Thread> {
      char name[32]; 
      int thread_id;
      int parent_id;
      void* stack_ptr;
      size_t stack_size;
      State state;
      ExceptionFrame* context_ptr;
      EntryFunction entry;

      Thread(const char* name, int thread_id, void* stack_ptr,
             size_t stack_size, EntryFunction entry, int priority);
      ~Thread() = default;
   };

   extern Thread* current_thread;
   extern cxx::IntrusivePQueue<Thread> thread_ready_pqueue;

   void create(int priority, void (*function)());
   void my_tid();
   void my_parent_tid();
   void yield();
   void exit();

} // namespace core::thread
