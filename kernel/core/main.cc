#include "platform/platform.h"

extern "C" void userspace_entry();

extern "C" void kernel_main() {
   platform::init();
   // ...
   // FIXME(kevin): Jump into EL0 and start the user-space program
   userspace_entry();
}
