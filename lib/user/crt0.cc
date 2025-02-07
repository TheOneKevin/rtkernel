#include <user/thread.h>
#include <platform/platform.h>

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

extern void main();
extern "C" void (*__init_array_start)();
extern "C" void (*__init_array_end)();
extern "C" int __program_end;

extern "C" [[noreturn]] void _start(void) {
   // Run .init_array
   for (auto* fn = &__init_array_start; fn != &__init_array_end; fn++) {
      (*fn)();
   }
   // FIXME(kevin): Set up userspace heap :0
   // Now run the main function
   main();
   // And when it exits, call the exit system call
   user::thread::exit();
   // Noreturn
   __builtin_unreachable();
}