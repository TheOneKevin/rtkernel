#include <user/syscalls.h>

using namespace user::syscalls;

void main() {
   while (true) {
      AwaitEvent(Event::UPDATE_TIME);
   }
}