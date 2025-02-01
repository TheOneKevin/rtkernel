#pragma once

#include <stdint.h>

namespace user::thread {

   int create(int priority, void (*function)());
   int my_tid();
   int my_parent_tid();
   [[noreturn]] void yield();
   [[noreturn]] void exit();

} // namespace user::thread
