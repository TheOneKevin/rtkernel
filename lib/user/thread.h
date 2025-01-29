#pragma once

#include <stdint.h>

namespace user::thread {

   int create(int priority, void (*function)());
   uint64_t my_tid();
   int my_parent_tid();
   void yield();
   void exit();

} // namespace user::thread
