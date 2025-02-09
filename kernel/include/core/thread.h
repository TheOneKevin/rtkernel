#pragma once

#include <cxx/linked_list.h>
#include <libkernel/assert.h>

#include "core/vm.h"
#include "platform/exception.h"

namespace core::thread {

   constexpr int MaxPriorityNum = 32;
   constexpr int MaxThreadsNum = 64;
   constexpr auto MaxMessageLength = 256;
   struct Thread;

   /**
    * @brief The node structure for the thread ID linked list.
    */
   // FIXME(kevin): remove this when fix the problem of `cxx::IntrusiveList<Thread>` inside `Thread`
   struct NodeTid final : public cxx::IntrusiveListNode<NodeTid> {
      int64_t tid;
      NodeTid(int64_t tid) : tid(tid) {}
   };

   /**
    * @brief The IPC structure for inter-thread communication.
    */
   struct Ipc final {
      /// @brief Finite state machine states describing IPC lifecycle
      enum class State { INITIAL, AWAIT_SEND, AWAIT_RECEIVE, AWAIT_REPLY };

      /// @brief The current state of the IPC, see the `Ipc::State` enum
      State state = State::INITIAL;
      /// @brief Buffer to hold send/reply
      uint8_t buf[MaxMessageLength];
      union {
         /// @brief Metadata to keep when thread is sending data (`state != AWAIT_SEND`)
         struct {
            /// @brief Sent message length
            int msg_len;
            /// @brief The user's reply buffer maximum size
            int expected_reply_len;
            /// @brief Pointer to the user's reply buffer in the thread's ASPACE
            char* user_reply_buf;
            /// @brief The thread to send the message to
            Thread* receiver;
         } send;
         /// @brief Metadata to keep when thread is expecting to receive (`state == AWAIT_SEND`)
         struct {
            /// @brief The user's result TID buffer
            int* user_tid_buf;
            /// @brief The user's buffer to copy sent messages into
            char* user_send_buf;
            /// @brief The maximum size of `user_send_buf`
            int expected_send_len;
         } receive;
      };
   };

   /**
    * @brief The thread descriptor structure.
    */
   struct Thread final : public cxx::IntrusiveListNode<Thread> {
      /// @brief Finite state machine states describing thread lifecycle
      enum State { INVALID, NEW, READY, RUNNING, WAITING };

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
      /// @brief IPC context
      Ipc ipc;
      /// @brief Threads waiting to send IPC to this thread
      // FIXME(kevin): compiler will complain for `cxx::IntrusiveList<Thread>`
      cxx::IntrusiveList<NodeTid> mailbox;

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

   void send(int tid, const char* msg, int msglen, char* reply, int replylen);

   void receive(int* tid, char* msg, int msglen);

   void reply(int tid, void* reply, int replylen);

   /**
    * @brief Set the current thread to be ready.
    */
   static inline void current_set_ready() {
      extern Thread* current_thread_mut;
      current_thread_mut->state = Thread::READY;
   }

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
    * @brief Get the read-only current thread pointer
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
    * @brief Get the read-only thread pointer by the thread ID
    *
    * @param tid
    * @return const Thread*
    */
   [[maybe_unused]] static inline const Thread* get_thread_by_id(int64_t tid) {
      extern Thread* thread_pool_head;
      return thread_pool_head + tid;
   }

} // namespace core::thread
