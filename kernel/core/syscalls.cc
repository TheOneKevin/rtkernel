#include <cxx/units.h>
#include "core/pmm.h"
#include "core/thread.h"
#include "core/syscalls.h"

using namespace core::thread;
void* operator new(size_t, void*) throw();

int64_t core::syscalls::Create(int priority, uint64_t entry_function) {
   void* new_thread_page = core::pmm::alloc_page();
   auto new_thread = new (new_thread_page)
      core::thread::Thread("new thread", entry_function, priority);
   return core::thread::create(*new_thread);
}

int64_t core::syscalls::MyTid() {
   return thread::current_thread->user_tid;
}

int64_t core::syscalls::MyParentTid() {
   return thread::current_thread->user_pid;
}

void core::syscalls::Yield() {
   core::thread::yield();
}

void core::syscalls::Exit() {
   core::thread::exit();
}
