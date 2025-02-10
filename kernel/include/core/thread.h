#pragma once

#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <elf/elf.h>

#include "core/vm.h"
#include "platform/exception.h"

namespace core::thread {

   /**
    * @brief
    * ...
    */
   struct Thread : public cxx::IntrusiveListNode<Thread> {
      /// @brief Finite state machine states describing thread lifecycle
      enum State { NEW, CONTINUE };
      /// @brief The name of the task, to be used for debug only
      char name[64];
      /// @brief The user-facing thread ID
      int64_t user_tid;
      /// @brief The thread's parent's thread ID
      int64_t user_pid;
      /// @brief The state of the thread, see the `Thread::State` enum
      State state;
      /// @brief Thread's entry address, here for ease of access
      uint64_t entry_address;
      /// @brief Address for thread's fake TLS section, 0 if there is no TLS
      uint64_t tls_address;
      /// @brief Saved thread state
      platform::exception::Frame saved_context;
      /// @brief The address space of the thread
      mem::AddressSpace aspace;
      /// @brief Default constructor for the thread
      Thread(mem::Page* l0, int priority) : cxx::IntrusiveListNode<Thread>{}, aspace{l0} {
         (void)priority;
      }
   };

   /// @brief A global read-only pointer to the current thread.
   extern Thread const* current_thread;

   /// @brief Global mutable pointer to the current thread. Proceed with caution!
   extern Thread* current_thread_mut;

   /**
    * @brief Initializes all the tasking structures and such.
    */
   void init();

   /**
    * @brief Creates a new thread and adds it to the scheduling queue.
    *
    * @param name Name of the new thread, for debugging only.
    * @param image The ELF image for the thread to load.
    * @param priority The priority of the new thread.
    * @return Returns `E::OK` if it succeeds
    */
   Result<void> create(const char* name, elf::Parser const& image, int priority);

   /**
    * @brief Invoke the scheduler to decide which task to switch to next.
    */
   void schedule();

   /**
    * @brief Switches the current task to the `other` task. The user address
    * space in `TTBR0` is also switched by this function, and the task address
    * space is made visible.
    *
    * @param other
    */
   void switch_to(Thread* other);

   /**
    * @brief Exits the current task.
    */
   void exit();

   /**
    * @brief Saves the exception frame context into the per-task structure.
    *
    * @param frame The frame to save.
    */
   [[maybe_unused]] static inline void save_thread_state(platform::exception::Frame* frame) {
      cxx::memcpy(&current_thread_mut->saved_context, frame, sizeof(platform::exception::Frame));
   }

   /**
    * @brief Restores the per-task frame context into the exception frame.
    *
    * @param where The the per-task frame should be restored into.
    */
   [[maybe_unused]] static inline void restore_thread_state(platform::exception::Frame* where) {
      cxx::memcpy(where, &current_thread->saved_context, sizeof(platform::exception::Frame));
   }

   /**
    * @brief Get the current thread's mutable context object
    *
    * @return platform::exception::Frame&
    */
   [[maybe_unused]] static inline platform::exception::Frame& get_context() {
      return current_thread_mut->saved_context;
   }

} // namespace core::thread
