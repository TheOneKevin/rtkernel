#include <cxx/units.h>
#include <user/rpc.h>
#include <user/thread.h>
#include <user/print.h>

using namespace user;

void main() {
   while (true) {
      thread::yield();
      asm volatile("wfi");
   }
}
