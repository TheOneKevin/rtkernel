#include "core/thread.h"
#include "core/syscalls.h"
#include "platform/exception.h"

using namespace core::thread;
using namespace core::syscalls;
using namespace platform::exception;

extern "C" void vector_table_init();

void platform::exception::init() {
   vector_table_init();
}

uint32_t uint64_extract_bits(uint64_t number, int high, int low) {
   uint64_t mask;
   if (high - low + 1 == 64) {
      mask = ~0ULL;
   } else {
      mask = ((1ULL << (high - low + 1)) - 1) << low;
   }

   return (number & mask) >> low;
}

extern "C" void sync_exception_handler(ExceptionFrame* frame) {
   uint64_t esr = 0;
   asm volatile("mrs %0, esr_el1" : "=r"(esr));

   uint32_t ec = uint64_extract_bits(esr, 31, 26);
   uint32_t iss = uint64_extract_bits(esr, 24, 0);

   switch (ec) {
   case 0b010101: {  // syscall from aarch64
      auto syscall_id = static_cast<SyscallID>(iss);
      syscall_handler(syscall_id, frame);
      break;
   }
   default:
      // TODO: unhandled exceptions
      break;
   }

   // Finally return to the the assembly code to get back to the user space.
   // See kernel/platform/exception.S::set_up_and_eret for details
   if (current_thread->state == NEW) {
      asm volatile("mov x0, #0\n"
                   "mov x1, %0\n"
                   "mov x2, %1\n"
                   ::"r"(current_thread->stack_ptr),
                     "r"(current_thread->entry)
                   : "x0", "x1", "x2");
   } else {
      asm volatile("mov x0, #1\n"
                   "mov x1, %0\n"
                   ::"r"(current_thread->context_ptr)
                   : "x0", "x1");
   }
}
