#include "user/thread.h"
#include "core/syscalls.h"
#include <stdint.h>

using namespace core::syscalls;

int user::thread::create(int priority, void (*function)()) {
   uint64_t thread_id = 0;
   asm volatile("svc %0"
                : "=r"(thread_id)
                : "r"(priority), "r"(function), "i"(SyscallID::THREAD_CREATE)
                : "memory");
   return thread_id;
}

int user::thread::my_tid() {
   uint64_t thread_id = 0;
   asm volatile("svc %0"
                : "=r"(thread_id)
                : "i"(SyscallID::THREAD_MY_TID)
                : "memory");
   return thread_id;
}

int user::thread::my_parent_tid() {
   uint64_t thread_id = 0;
   asm volatile("svc %0"
                : "=r"(thread_id)
                : "i"(SyscallID::THREAD_MY_PARENT_TID)
                : "memory");
   return thread_id;
}

void user::thread::yield() {
   asm volatile("svc %0"
                :
                : "i"(SyscallID::THREAD_YIELD)
                : "memory");
}

void user::thread::exit() {
   asm volatile("svc %0"
                :
                : "i"(SyscallID::THREAD_EXIT)
                : "memory");
}
