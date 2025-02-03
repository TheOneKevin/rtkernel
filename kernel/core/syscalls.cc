#include "core/syscalls.h"

#include <cxx/new.h>
#include <cxx/units.h>

#include "core/thread.h"

using namespace core::thread;

int64_t core::syscalls::Create(int priority, uint64_t entry) {
   auto thread_boxed = core::thread::create("new thread", entry, priority);
   if (!thread_boxed) return -1;
   return thread_boxed.unwrap()->user_tid;
}

int64_t core::syscalls::MyTid() { return thread::current_thread->user_tid; }

int64_t core::syscalls::MyParentTid() { return thread::current_thread->user_pid; }

void core::syscalls::Yield() { core::thread::schedule(); }

void core::syscalls::Exit() { core::thread::exit(); }
