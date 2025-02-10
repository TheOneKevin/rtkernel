#include <cxx/new.h>
#include <cxx/units.h>

#include "core/syscalls.h"
#include "core/thread.h"

using namespace core::thread;

int64_t core::syscalls::Create(int priority, uint64_t entry) {
   // void* buf = core::mem::alloc_page();
   // auto thread = new (buf) core::thread::Thread("new thread", entry, priority);
   // core::thread::create(*thread);
   // return thread->user_tid;
   (void)priority;
   (void)entry;
   return -1;
}