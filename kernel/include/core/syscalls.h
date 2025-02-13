/**
 * @brief
 * This file defines the system call implementation functions in the kernel.
 * The actual code to intercept and handle system calls is located elsewhere.
 */

#pragma once

#include <stdint.h>

namespace core::syscalls {

   void Create(int priority, uint64_t entry);
   void MyTid();
   void MyParentTid();
   void Yield();
   void Exit();

   void Send(int tid, const char *msg, int msglen, char *reply, int replylen);
   void Receive(int *tid, char *msg, int msglen);
   void Reply(int tid, void *reply, int replylen);

} // namespace core::syscalls
