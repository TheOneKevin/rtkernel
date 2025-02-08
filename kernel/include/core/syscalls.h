/**
 * @brief
 * This file defines the system call implementation functions in the kernel.
 * The actual code to intercept and handle system calls is located elsewhere.
 */

#pragma once

#include <stdint.h>

#include "core/thread.h"

namespace core::syscalls {

   static inline void create(int priority, uint64_t entry) {
      auto new_tid_r = thread::create("new thread", reinterpret_cast<void*>(entry), priority);
      if (new_tid_r.status() == E::INVALID_ARGUMENT) [[unlikely]] {
         thread::current_set_retcode(static_cast<uint64_t>(-1));
      } else if (!new_tid_r) [[unlikely]] {
         thread::current_set_retcode(static_cast<uint64_t>(-2));
      } else {
         thread::current_set_retcode(new_tid_r.unwrap());
      }
   }

   static inline void my_tid() {
      thread::current_set_retcode(static_cast<uint64_t>(thread::current_thread()->user_tid));
   }

   static inline void my_parent_id() {
      thread::current_set_retcode(static_cast<uint64_t>(thread::current_thread()->user_pid));
   }

   static inline void yield() { thread::current_yield(); }

   static inline void exit() { thread::current_exit(); }

} // namespace core::syscalls
