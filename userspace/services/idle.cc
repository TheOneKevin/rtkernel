#include <cxx/units.h>
#include <user/rpc.h>
#include <user/thread.h>
#include <user/print.h>
#include "user/syscalls.h"

using namespace user;

void main() {
   syscalls::AwaitEvent(Event::SET_IDLE_THREAD);
   while (true) {
      thread::yield();
      asm volatile("wfi");
   }
}
