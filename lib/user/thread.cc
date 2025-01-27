#include <stdint.h>

#include "user/syscalls.h"
#include "user/thread.h"

int user::thread::create(int priority, void (*function)()) {
  uint64_t thread_id = 0;
  asm volatile("svc %3"
               : "=r"(thread_id)
               : "r"(priority), "r"(function),
                 "i"(user::SystemCallId::THREAD_CREATE)
               : "memory");
  return thread_id;
}

uint64_t user::thread::my_tid() {
  uint64_t thread_id = 0;
  asm volatile("svc %1"
               : "=r"(thread_id)
               : "i"(user::SystemCallId::THREAD_MY_TID)
               : "memory");
  return thread_id;
}

int user::thread::my_parent_tid() {
  uint64_t thread_id = 0;
  asm volatile("svc %1"
               : "=r"(thread_id)
               : "i"(user::SystemCallId::THREAD_MY_PARENT_TID)
               : "memory");
  return thread_id;
}

void user::thread::yield() {
  asm volatile("svc %0" : : "i"(user::SystemCallId::THREAD_YIELD) : "memory");
}

void user::thread::exit() {
  asm volatile("svc %0" : : "i"(user::SystemCallId::THREAD_EXIT) : "memory");
}
