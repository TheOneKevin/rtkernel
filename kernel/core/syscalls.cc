#include "core/thread.h"
#include "core/syscalls.h"

int64_t core::syscalls::Create(int priority, void (*function)()) {
   (void) priority;
   (void) function;
   return 0;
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
