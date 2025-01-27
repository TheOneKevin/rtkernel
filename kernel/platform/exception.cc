#include "core/thread.h"
#include "core/syscalls.h"
#include "libkernel/stdio.h"
#include "libkernel/assert.h"
#include "platform/exception.h"

using namespace core::thread;
using namespace core::syscalls;
using namespace libkernel;
using namespace platform::exception;

extern "C" void vector_table_init();

void platform::exception::init() {
   vector_table_init();
}

static uint32_t uint64_extract_bits(uint64_t number, int high, int low) {
   uint64_t mask;
   if (high - low + 1 == 64) {
      mask = ~0ULL;
   } else {
      mask = ((1ULL << (high - low + 1)) - 1) << low;
   }

   return (number & mask) >> low;
}

static void dump_frame(ExceptionFrame* frame) {
   for (int i = 0; i < 30; i += 4) {
      out("x%d: 0x%016lx  x%d: 0x%016lx  x%d: 0x%016lx  x%d: 0x%016lx\n",
          i, frame->x[i], i + 1, frame->x[i + 1], i + 2,
         frame->x[i + 2], i + 3, frame->x[i + 3]);
   }
   out("lr: 0x%016lx  elr: 0x%016lx  sp: 0x%016lx  pstate: 0x%016lx\r\n",
       frame->link_register, frame->ret_addr, frame->stack_ptr, frame->pstate);
}

extern "C" void sync_exception_handler(ExceptionFrame* frame) {
   uint64_t esr = 0;
   asm volatile("mrs %0, ESR_EL1" : "=r"(esr));

   uint32_t ec = uint64_extract_bits(esr, 31, 26);
   uint32_t iss = uint64_extract_bits(esr, 24, 0);
   out("ESR_EL1: 0x%016lx, EC: 0x%02x, ISS: 0x%08x\n", esr, ec, iss);

   switch (ec) {
   case 0b010101: {  // syscall from aarch64
      auto syscall_id = static_cast<SyscallID>(iss);
      syscall_handler(syscall_id, frame);
      break;
   }
   default:
      err("Unhandled Exception. Dumping the frame:\r\n");
      dump_frame(frame);
      panic("Unhandled Exception");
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
