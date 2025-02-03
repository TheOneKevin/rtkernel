/**
 * @brief
 * This file defines the system call implementation functions in the kernel.
 * The actual code to intercept and handle system calls is located elsewhere.
 */

#pragma once

#include <stdint.h>

#include "core/thread.h"

namespace core::syscalls {

   int64_t Create(int priority, uint64_t entry_function);
   int Send(int tid, const char *msg, int msglen, char *reply, int replylen);
   int Receive(int *tid, char *msg, int msglen);
   int Reply(int tid, void *reply, int replylen);

   [[maybe_unused]] static int64_t MyTid() {
      return thread::current_thread()->user_tid; //
   }
   [[maybe_unused]] static int64_t MyParentTid() {
      return thread::current_thread()->user_pid; //
   }
   [[maybe_unused]] static void Yield() {
      core::thread::schedule(); //
   }
   [[maybe_unused]] static void Exit() {
      core::thread::exit(); //
   }

} // namespace core::syscalls
