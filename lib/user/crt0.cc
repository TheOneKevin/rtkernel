#include <stdio.h>
#include <user/print.h>
#include <user/rpc.h>
#include <user/thread.h>

#include <cstring>

#include "core/constants.h"
#include "platform/platform.h"

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

extern void main();
extern "C" int __init_array_start;
extern "C" int __init_array_end;
extern "C" int __program_end;
int errno;
uint64_t __program_segment_end;
namespace user::internal {
   char stream_buffer[PrintBufferSize];
   char* out_buf_ptr;
} // namespace user::internal

FILE* stdout;
FILE* stderr;
static FILE __stdout_obj;
static FILE __stderr_obj;
static char env[256];

extern "C" char* getenv(const char* name) {
   /*
   if(!std::strcmp(name, "LIBUNWIND_PRINT_APIS")) return env;
   if(!std::strcmp(name, "LIBUNWIND_PRINT_UNWINDING")) return env;
   if(!std::strcmp(name, "LIBUNWIND_PRINT_DWARF")) return env;
   */
   (void)env;
   return NULL;
}

extern "C" void putchar_(char c) { user::internal::stdout_(c, nullptr); }

extern "C" int fflush(FILE* fp) {
   if (fp != stdout && fp != stderr) return 0;
   user::internal::stdout_('\n', nullptr);
   return 0;
}

extern "C" void _Exit(int ec) {
   if (ec != 0) {
      user::print("[%lld] Exiting with error code %d\r\n", user::thread::get_tid(), ec);
   }
   user::thread::exit();
}

extern "C" void __assert_fail(const char* expr, const char* file, unsigned int line,
                              const char* function) {
   /*
   user::print(
      "Assert failed at %s:%d\r\n"
      "              in \"%s\"\r\n"
      "              TID %lld\r\n",
      loc.file_name(), loc.line(), loc.function_name(), user::thread::get_tid());
   */
   printf("Assertion failed: %s (%s: %s: %u)\n", expr, file, function, line);
   abort();
}

extern "C" [[noreturn]]
void _start(void) {
   (void)user::thread::get_tid();
   stdout = &__stdout_obj;
   stderr = &__stderr_obj;
   // Initialize the I/O buffers before anything else
   cxx::memset(user::internal::stream_buffer, 0, user::internal::PrintBufferSize);
   user::internal::out_buf_ptr = user::internal::stream_buffer;
   // Run .init_array
   uint64_t ctor_start_addr = reinterpret_cast<uint64_t>(&__init_array_start);
   uint64_t ctor_end_addr = reinterpret_cast<uint64_t>(&__init_array_end);
   for (auto p = ctor_start_addr; p < ctor_end_addr; p += sizeof(void*)) {
      uint64_t fn_addr = *reinterpret_cast<uint64_t*>(p);
      reinterpret_cast<void (*)()>(fn_addr)();
   }
   // Set up userspace heap
   __program_segment_end = core::UserHeapRange.start;
   // Now run the main function
   main();
   // FIXME(kevin): Flush buffers when exiting

   // And when it exits, call the exit system call
   user::thread::exit();
}