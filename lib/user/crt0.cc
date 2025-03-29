#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <user/private/_IO_FILE.h>

#include "core/constants.h"
#include "platform/platform.h"
#include "user/thread.h"

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

namespace user::internal {
   std::vector<std::string> args_;
   std::unordered_map<std::string, std::string> environ_;
   std::string stdio_file_path_;
} // namespace user::internal

//===----------------------------------------------------------------------===//
// Extern hooks and symbols
//===----------------------------------------------------------------------===//

extern void main();
extern "C" WEAK void __crt0_init_hook();

extern "C" int __init_array_start;
extern "C" int __init_array_end;
extern "C" int __program_end;

//===----------------------------------------------------------------------===//
// Declare any storage globals here
//===----------------------------------------------------------------------===//

int errno;
uint64_t __program_segment_end;
FILE* stdin;
FILE* stdout;
FILE* stderr;

//===----------------------------------------------------------------------===//
// Start function below here
//===----------------------------------------------------------------------===//

extern "C" [[noreturn]]
void _start(void) {
   // Run .init_array
   uint64_t ctor_start_addr = reinterpret_cast<uint64_t>(&__init_array_start);
   uint64_t ctor_end_addr = reinterpret_cast<uint64_t>(&__init_array_end);
   for (auto p = ctor_start_addr; p < ctor_end_addr; p += sizeof(void*)) {
      uint64_t fn_addr = *reinterpret_cast<uint64_t*>(p);
      reinterpret_cast<void (*)()>(fn_addr)();
   }

   // Set up userspace heap
   __program_segment_end = core::UserHeapRange.start;

   // Prepare to receive the arguments, unless we're the initial thread
   if (user::thread::get_parent_tid() != tid_t::INVALID) {
      user::rpc::server().add_handler<user::internal::_get_thread_args>();
      user::rpc::server().listen_once();
   } else {
      // Otherwise, fake arg0 for initd
      user::internal::args_.push_back("");
   }
   user::rpc::server().add_handler<user::internal::_signal_thread_exit>();

   // Run pre-setup tasks
   __crt0_init_hook();

   // Now run the main function
   main();

   // And when it exits, call the exit system call
   exit(0);
}
