#include "core/syscalls.h"

#include <cxx/new.h>
#include <cxx/units.h>

#include "core/thread.h"

using namespace core::thread;

int64_t core::syscalls::Create(int priority, uint64_t entry) {
   auto thread_boxed = core::thread::create("new thread", entry, priority);
   if (!thread_boxed) return -1;
   auto thread = thread_boxed.unwrap();
   add_to_queue(thread);
   return thread->user_tid;
}
