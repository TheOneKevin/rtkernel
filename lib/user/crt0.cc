#include <platform/platform.h>
#include <user/thread.h>
#include <user/print.h>

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

extern void main();
extern "C" void (*__init_array_start)();
extern "C" void (*__init_array_end)();
extern "C" int __program_end;
namespace user::internal {
   extern char stream_buffer[PrintBufferSize];
   extern char* out_buf_ptr;
} // namespace user::internal

extern "C" [[noreturn]] void _start(void) {
   // Run .init_array
   for (auto* fn = &__init_array_start; fn != &__init_array_end; fn++) {
      (*fn)();
   }
   // Initialize the I/O buffers
   cxx::memset(user::internal::stream_buffer, 0, user::internal::PrintBufferSize);
   user::internal::out_buf_ptr = user::internal::stream_buffer;
   // FIXME(kevin): Set up userspace heap :0
   // Now run the main function
   main();
   // And when it exits, call the exit system call
   user::thread::exit();
   // Noreturn
   __builtin_unreachable();
}