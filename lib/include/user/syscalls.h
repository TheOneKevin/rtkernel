/**
 * @brief
 * This file defines the system call numbers that the kernel consumes.
 * There should only be constants in this file and nothing else, as this
 * file will be shared between the kernel and user libraries.
 */

#pragma once

#include <stdint.h>

namespace user {

   enum class SystemCallId : uint16_t {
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

}
