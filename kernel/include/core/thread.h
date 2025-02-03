#pragma once

#include <cxx/priority_queue.h>
#include <cxx/string.h>

#include "platform/exception.h"

namespace core::thread {

   /**
    * @brief
    * ...
    */
   struct Thread : public cxx::IntrusivePQueueNode<Thread> {
      /// @brief Finite state machine states describing thread lifecycle
      enum State { NEW, CONTINUE };

      /// @brief The maximum length of a thread's name
      constexpr static int MAX_NAME_LEN = 32;

      /// @brief The name of the task, to be used for debug only
      char name[MAX_NAME_LEN];
      /// @brief The user-facing thread ID
      int64_t user_tid;
      /// @brief The thread's parent's thread ID
      int64_t user_pid;
      /// @brief The size of the thread's stack, in pages
      unsigned stack_size;
      /// @brief The state of the thread, see the `Thread::State` enum
      State state;
      /// @brief The virtual address of the thread's entry point
      uint64_t entry_address;
      /// @brief Saved thread state
      platform::exception::Frame saved_context;

      Thread(const char* name, uint64_t entry_address, int priority);
      ~Thread() = default;
   };

   /**
    * @brief
    * A global read-only pointer to the current thread.
    */
   extern Thread const* current_thread;

   void init();
   void create(Thread& thread, bool add_to_queue = true);
   void save_thread_state(platform::exception::Frame*);
   void restore_thread_state(platform::exception::Frame*);
   void schedule();
   void switch_to(Thread* other);
   platform::exception::Frame& get_context();
   void yield();
   void exit();

} // namespace core::thread
