#pragma once

#include <cxx/linked_list.h>

namespace core::thread {

   typedef void (*ThreadEntryFunction)();

   struct Thread : cxx::IntrusiveListNode<Thread, 2> {
      char name[32];
      int thread_id;
      int priority;
      ThreadEntryFunction entry;
      void* stack;
      size_t stack_size;
   };

   /**
    * @brief
    * List of all tasks, including ones that are not active, but still
    * alive (i.e., in other parts of the lifecycle)
    */
   extern cxx::IntrusiveList<Thread, 0> g_thread_list;

   /**
    * @brief
    * List of all active/running tasks
    */
   extern cxx::IntrusiveList<Thread, 1> g_active_queue;

} // namespace core::thread
