#pragma once

#include <user/syscalls.h>
#include <user/thread.h>

namespace user::thread {

   static inline int create(int priority, void (*function)()) {
      return user::syscalls::svc<user::syscalls::ID::THREAD_CREATE>(priority, (uint64_t)function);
   }

   static inline int my_tid() { return user::syscalls::svc<user::syscalls::ID::THREAD_MY_TID>(); }

   static inline int my_parent_tid() {
      return user::syscalls::svc<user::syscalls::ID::THREAD_MY_PARENT_TID>();
   }

   static inline void yield() { user::syscalls::svc<user::syscalls::ID::THREAD_YIELD>(); }

   [[noreturn]] static inline void exit() {
      user::syscalls::svc<user::syscalls::ID::THREAD_EXIT>();
      __builtin_unreachable();
   }

   static inline int send(int tid, const char* msg, int msglen, char* reply, int rplen) {
      return user::syscalls::svc<user::syscalls::ID::THREAD_SEND>(tid, msg, msglen, reply, rplen);
   }

   static inline int receive(int* tid, char* msg, int msglen) {
      return user::syscalls::svc<user::syscalls::ID::THREAD_RECEIVE>(tid, msg, msglen);
   }

   static inline int reply(int tid, const char* reply, int rplen) {
      return user::syscalls::svc<user::syscalls::ID::THREAD_REPLY>(tid, reply, rplen);
   }

} // namespace user::thread
