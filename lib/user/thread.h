#pragma once

#include "user/syscalls.h"

namespace user::thread {

   int create(int priority, const char* thread_name);
   [[noreturn]] static inline auto exit() { user::syscalls::Exit(); }
   static inline auto yield() { user::syscalls::Yield(); }

} // namespace user::thread
