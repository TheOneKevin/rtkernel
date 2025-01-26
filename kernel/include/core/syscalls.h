#pragma once

#include <stdint.h>
#include "platform/exception.h"

namespace core::syscalls {

   enum SyscallID : uint16_t {
      THREAD_CREATE = 0,
      THREAD_MY_TID,
      THREAD_MY_PARENT_TID,
      THREAD_YIELD,
      THREAD_EXIT,
   };

   using ExceptionFrame = platform::exception::ExceptionFrame;

   void syscall_handler(SyscallID syscall_id, ExceptionFrame* frame);

} // namespace core::syscalls
