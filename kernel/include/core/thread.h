#pragma once

#include <cxx/priority_queue.h>
#include <cxx/string.h>
#include <libkernel/status.h>
#include <libkernel/stdio.h>

#include "cxx/linked_list.h"
#include "platform/exception.h"

namespace core::thread {

   constexpr auto MaxNumThreads = 256;
   constexpr auto MaxMessageLength = 256;
   struct Thread;

   struct Ipc final {
      enum class State { INITIAL, AWAIT_SEND, AWAIT_RECEIVE, AWAIT_REPLY };
      /// @brief Buffer to hold send/reply
      uint8_t buf[MaxMessageLength];
      union {
         /// @brief Metadata to keep when thread is sending data (`state != AWAIT_SEND`)
         struct {
            /// @brief Sent message length
            size_t msg_len;
            /// @brief The user's reply buffer maximum size
            size_t expected_reply_len;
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
            size_t expected_send_len;
         } receive;
      };
      State state = State::INITIAL;
   };

   /**
    * @brief
    * ...
    */
   struct Thread final : public cxx::IntrusiveListNode<Thread> {
      /// @brief Finite state machine states describing thread lifecycle
      enum class State { INVALID, NEW, RUNNING, WAITING };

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
      /// @brief IPC context
      Ipc ipc;
      /// @brief Threads waiting to send IPC to this thread
      cxx::IntrusiveList<Thread> mailbox;

      Thread(int priority) : state{State::INVALID}, ipc{} { (void)priority; }
      ~Thread() = default;

      /**
       * @brief Set the system call return code
       *
       * @param rc The return value
       */
      void set_retcode(uint64_t rc) {
         libkernel::log("[%lld] RC = %lld\r\n", user_tid, rc);
         saved_context.x[0] = rc;
      }
   };

   /**
    * @brief
    * A global read-only pointer to the current thread.
    */
   static inline auto* current_thread() {
      extern Thread* current_thread_mut;
      return current_thread_mut;
   }

   void init();
   Result<Thread*> create(const char* name, uint64_t entry_address, int priority);
   void schedule(bool remove_from_queue = false);
   Thread* switch_to(Thread* other);
   void exit();

   static inline void add_to_queue(Thread* other) {
      extern cxx::IntrusiveList<Thread> thread_ready_queue;
      assert(other);
      thread_ready_queue.push_back(other);
   }

   static inline void save_thread_state(platform::exception::Frame* frame) {
      extern Thread* current_thread_mut;
      cxx::memcpy(&current_thread_mut->saved_context, frame, sizeof(platform::exception::Frame));
   }

   static inline void restore_thread_state(platform::exception::Frame* where) {
      cxx::memcpy(where, &current_thread()->saved_context, sizeof(platform::exception::Frame));
   }

   static inline auto& get_context() {
      extern Thread* current_thread_mut;
      return current_thread_mut->saved_context;
   }

   static inline Thread* get_thread_by_id(int64_t tid) {
      extern Thread* thread_slab_cache;
      return &thread_slab_cache[tid];
   }

} // namespace core::thread
