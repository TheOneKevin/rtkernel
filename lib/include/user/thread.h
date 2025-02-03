#pragma once

#include <stdint.h>

namespace user::thread {

   int create(int priority, void (*function)());
   int my_tid();
   int my_parent_tid();
   [[noreturn]] void yield();
   [[noreturn]] void exit();

   int send(int tid, const char* msg, int msglen, char* reply, int rplen);
   int receive(int* tid, char* msg, int msglen);
   int reply(int tid, const char* reply, int rplen);

} // namespace user::thread
