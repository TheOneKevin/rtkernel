#pragma once

/**
 * @brief
 * This file defines the system call numbers that the kernel consumes.
 * There should only be constants in this file and nothing else, as this
 * file will be shared between the kernel and user libraries.
 */

#pragma once

#include <stdint.h>

// FIXME(kevin): I will rename this file to "system.h"
namespace user::syscalls {

   enum class ID : unsigned {
      THREAD_CREATE = 0,
      THREAD_MY_TID,
      THREAD_MY_PARENT_TID,
      THREAD_YIELD,
      THREAD_EXIT,

      THREAD_SEND,
      THREAD_RECEIVE,
      THREAD_REPLY,

      // Keep this at the very bottom always
      TOTAL_SYSCALL_COUNT
   };

   enum class Event : unsigned {

      // Keep this at the very bottom always
      TOTAL_EVENTS_COUNT
   };

   template <ID N, typename... Args>
   requires (sizeof...(Args) <= 8)
   inline uint64_t svc(Args... args) {
      register uint64_t x0 asm("x0") = 0;
      register uint64_t x1 asm("x1") = 0;
      register uint64_t x2 asm("x2") = 0;
      register uint64_t x3 asm("x3") = 0;
      register uint64_t x4 asm("x4") = 0;
      register uint64_t x5 asm("x5") = 0;
      register uint64_t x6 asm("x6") = 0;
      register uint64_t x7 asm("x7") = 0;

      constexpr int arg_count = sizeof...(Args);
      uint64_t arg_array[] = {(uint64_t)(args)...};

      if constexpr (arg_count > 0) x0 = arg_array[0];
      if constexpr (arg_count > 1) x1 = arg_array[1];
      if constexpr (arg_count > 2) x2 = arg_array[2];
      if constexpr (arg_count > 3) x3 = arg_array[3];
      if constexpr (arg_count > 4) x4 = arg_array[4];
      if constexpr (arg_count > 5) x5 = arg_array[5];
      if constexpr (arg_count > 6) x6 = arg_array[6];
      if constexpr (arg_count > 7) x7 = arg_array[7];

      asm volatile("svc %1"
                   : "+r"(x0)
                   : "i"(N), "r"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5),
                     "r"(x6), "r"(x7));

      return x0;
   }
}
