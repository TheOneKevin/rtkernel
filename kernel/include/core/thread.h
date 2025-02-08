#pragma once

#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <elf/elf.h>
#include <libkernel/assert.h>

#include "core/vm.h"
#include "platform/exception.h"

namespace core::thread {

   constexpr int MaxPriorityNum = 32;
   constexpr int MaxThreadsNum = 64;

   /**
    * @brief The thread descriptor structure.
    */
   struct Thread : public cxx::IntrusiveListNode<Thread> {
      /// @brief Finite state machine states describing thread lifecycle
      enum State { INVALID, NEW, READY, RUNNING };
      /// @brief The name of the task, to be used for debug only
      char name[64];
      /// @brief The user-facing thread ID
      int64_t user_tid;
      /// @brief The thread's parent's thread ID
      int64_t user_pid;
      /// @brief The priority of the thread
      uint64_t priority;
      /// @brief The state of the thread, see the `Thread::State` enum
      State state;
      /// @brief Thread's entry address, here for ease of access
      uint64_t entry_address;
      /// @brief Saved thread state
      platform::exception::Frame saved_context;
      /// @brief The address space of the thread
      mem::AddressSpace aspace;
      /// @brief The elf image ptr of the thread
      void* image_ptr;

      /// @brief Default constructor for the thread
      Thread(mem::Page* l0, uint64_t priority);
      /// @brief Default destructor for the thread
      ~Thread() = default;

      /**
       * @brief Set the system call return code
       *
       * @param rc The return value
       */
      void set_retcode(uint64_t rc) {
         libkernel::log("[Thread %lld] ReturnCode = %lld\r\n", user_tid, rc);
         saved_context.x[0] = rc;
      }
   };

   /**
    * @brief Initializes all the tasking structures and such.
    */
   void init();

   /**
    * @brief Invoke the scheduler to decide which task to switch to next.
    */
   void schedule();

   /**
    * @brief Creates a new thread and adds it to the scheduling queue.
    *
    * @param name Name of the new thread, for debugging only.
    * @param image The ELF image for the thread to load.
    * @param priority The priority of the new thread.
    * @return Returns `E::OK` with the tid of created thread if it succeeds
    */
   Result<int64_t> create(const char* name, void* image_ptr, int priority);

   /**
    * @brief Set the current return code for the current thread
    *
    * @param rc The return code
    */
   static inline void current_set_retcode(uint64_t rc) {
      extern Thread* current_thread_mut;
      current_thread_mut->set_retcode(rc);
   }

   /**
    * @brief Yields the current task.
    */
   static inline void current_yield() {
      extern Thread* current_thread_mut;
      extern cxx::IntrusiveList<Thread> thread_ready_queue[MaxPriorityNum];
      auto& curr_priority_queue = thread_ready_queue[current_thread_mut->priority];
      assert(current_thread_mut == curr_priority_queue.first(),
             "Current thread is not the first in the queue of its priority");
      current_thread_mut->state = Thread::READY;
      curr_priority_queue.pop_front();
      curr_priority_queue.push_back(current_thread_mut);
   }

   /**
    * @brief Exits the current task.
    */
   static inline void current_exit() {
      extern Thread* current_thread_mut;
      extern cxx::IntrusiveList<Thread> thread_freelist;
      extern cxx::IntrusiveList<Thread> thread_ready_queue[MaxPriorityNum];
      auto& curr_priority_queue = thread_ready_queue[current_thread_mut->priority];
      assert(current_thread_mut == curr_priority_queue.first(),
             "Current thread is not the first in the queue of its priority");
      current_thread_mut->state = Thread::INVALID;
      curr_priority_queue.pop_front();
      thread_freelist.push_back(current_thread_mut);
   }

   /**
    * @brief Get the current thread pointer
    *
    * @return const Thread*
    */
   static inline const Thread* current_thread() {
      extern Thread* current_thread_mut;
      return current_thread_mut;
   }

   /**
    * @brief Saves the exception frame context into the per-task structure.
    *
    * @param frame The frame to save.
    */
   static inline void save_thread_state(platform::exception::Frame* frame) {
      extern Thread* current_thread_mut;
      cxx::memcpy(&(current_thread_mut->saved_context), frame, sizeof(platform::exception::Frame));
   }

   /**
    * @brief Restores the per-task frame context into the exception frame.
    *
    * @param where The the per-task frame should be restored into.
    */
   static inline void restore_thread_state(platform::exception::Frame* where) {
      extern Thread* current_thread_mut;
      cxx::memcpy(where, &(current_thread_mut->saved_context), sizeof(platform::exception::Frame));
   }

   /**
    * @brief Get the current thread's mutable context object
    *
    * @return platform::exception::Frame&
    */
   [[maybe_unused]] static inline platform::exception::Frame& get_context() {
      extern Thread* current_thread_mut;
      return current_thread_mut->saved_context;
   }

   /**
    * @brief Get the thread pointer by the thread ID
    *
    * @param tid
    * @return const Thread*
    */
   [[maybe_unused]] static inline const Thread* get_thread_by_id(int64_t tid) {
      extern Thread* thread_slab_cache;
      return &thread_slab_cache[tid];
   }

} // namespace core::thread
