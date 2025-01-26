#include "platform/exception.h"
#include "core/thread.h"
#include "core/syscalls.h"

using namespace core::thread;

void core::syscalls::syscall_handler(SyscallID syscall_id, ExceptionFrame* frame) {
   switch (syscall_id) {
   case THREAD_CREATE: {
      auto priority = frame->x[0];
      auto entry = reinterpret_cast<EntryFunction>(frame->x[1]);
      create(priority, entry);
      break;
   }
   case THREAD_MY_TID:
      my_tid();
      break;
   case THREAD_MY_PARENT_TID:
      my_parent_tid();
      break;
   case THREAD_YIELD:
      yield();
      break;
   case THREAD_EXIT:
      exit();
      break;
   }
}
