#include <platform/platform.h>
#include <user/print.h>
#include <user/thread.h>

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

extern void main();
extern "C" int __init_array_start;
extern "C" int __init_array_end;
extern "C" int __program_end;
namespace user::internal {
   extern char stream_buffer[PrintBufferSize];
   extern char* out_buf_ptr;
} // namespace user::internal

extern "C" [[noreturn]] void _start(void) {
   // Run .init_array
   uint64_t ctor_start_addr = reinterpret_cast<uint64_t>(&__init_array_start);
   uint64_t ctor_end_addr = reinterpret_cast<uint64_t>(&__init_array_end);
   for(auto fn = ctor_start_addr; fn < ctor_end_addr; fn += sizeof(void*)) {
      reinterpret_cast<void(*)()>(fn)();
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