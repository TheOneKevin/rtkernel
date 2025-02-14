/**
 * @brief
 * This file defines the system call implementation functions in the kernel.
 * The actual code to intercept and handle system calls is located elsewhere.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/thread.h"

namespace core::syscalls {

   using core::thread::tid_t;

   void Create(int priority, uint64_t entry);
   void MyTid();
   void MyParentTid();
   void Yield();
   void Exit();

   void Send(tid_t tid, const void *msg, size_t msglen, void *reply, size_t replylen);
   void Receive(tid_t *tid, void *msg, size_t msglen);
   void Reply(tid_t tid, void *reply, size_t replylen);

   void AwaitEvent(int event_id);

} // namespace core::syscalls
