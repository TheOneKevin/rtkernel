#include "core/syscalls.h"

#include <cxx/new.h>
#include <cxx/units.h>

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

int64_t core::syscalls::MyTid() { return thread::current_thread->user_tid; }

int64_t core::syscalls::MyParentTid() { return thread::current_thread->user_pid; }

void core::syscalls::Yield() { core::thread::schedule(); }

void core::syscalls::Exit() { core::thread::exit(); }
