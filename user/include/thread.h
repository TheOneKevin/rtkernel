#pragma once

namespace user::thread {

   int create(int priority, void (*function)());
   int my_tid();
   int my_parent_tid();
   void yield();
   void exit();

} // namespace user::thread
