#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <user/private/_IO_FILE.h>

#include "core/constants.h"
#include "platform/platform.h"

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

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

   // Run pre-setup tasks
   __crt0_init_hook();

   // Now run the main function
   main();

   // And when it exits, call the exit system call
   exit(0);
}
