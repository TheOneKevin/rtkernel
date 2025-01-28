/**
 * @brief
 * This file defines the system call implementation functions in the kernel.
 * The actual code to intercept and handle system calls is located elsewhere.
 */

#pragma once

#include <stdint.h>

namespace core::syscalls {

   int64_t Create(int priority, uint64_t entry_function);
   int64_t MyTid();
   int64_t MyParentTid();
   void Yield();
   void Exit();

} // namespace core::syscalls
