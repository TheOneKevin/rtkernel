/**
 * @brief
 * This file defines the system call implementation functions in the kernel.
 * The actual code to intercept and handle system calls is located elsewhere.
 */

#pragma once

#include <stdint.h>

#include "core/thread.h"

namespace core::syscalls {

   void Create(int priority, uint64_t entry_function);
   void Send(int tid, const char *msg, int msglen, char *reply, int replylen);
   void Receive(int *tid, char *msg, int msglen);
   void Reply(int tid, void *reply, int replylen);

   [[maybe_unused]] static void MyTid() {
      thread::current_thread()->set_retcode(thread::current_thread()->user_tid);
   }
   [[maybe_unused]] static void MyParentTid() {
      thread::current_thread()->set_retcode(thread::current_thread()->user_pid);
   }
   [[maybe_unused]] static void Yield() {
      core::thread::schedule(); //
   }
   [[maybe_unused]] static void Exit() {
      core::thread::exit(); //
   }

} // namespace core::syscalls
