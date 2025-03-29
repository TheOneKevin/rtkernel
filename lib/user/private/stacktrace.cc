#include <user/private/stacktrace.h>

#include <system_error>

#include "core/constants.h"
#include "cxx/utility.h"
#include "user/print.h"

using namespace user::internal;

/**
 * AArch64 function stack layout:
 * 
 * ^^^ Stack top direction ^^^
 * Frame[i-1] FP  <- Frame[i] FP
 * Frame[i-1] PC  <- FP+8
 * Frame[i-1] SP  <- FP+16
 * 
 */
static NOINLINE std::error_code unwind_frame(stackframe *frame) {
   uint64_t high, low;
   uint64_t fp = frame->fp;
   low = frame->sp;
   high = core::UserStackRange.end;
   if (fp < low || fp > high - 0x18 || fp & 0xf) {
      return std::make_error_code(std::errc::invalid_argument);
   }
   frame->sp = fp + 16;
   frame->fp = *(uint64_t *)(fp);
   frame->pc = *(uint64_t *)(fp + 8);
   return std::error_code();
}

static NOINLINE void *get_pc() { return __builtin_return_address(0); }

NOINLINE void user::internal::walk_stackframe(FnStackWalkerT fn, void *data) {
   stackframe frame{};
   try {
      register unsigned long current_sp asm("sp");
      frame.fp = (uint64_t)__builtin_frame_address(0);
      frame.sp = current_sp;
      frame.pc = (uint64_t)get_pc();
   } catch (...) {
      user::log("Failed to walk stack frame!\r\n");
      return;
   }
   while (1) {
      std::error_code ret{};
      if (fn(&frame, data)) break;
      ret = unwind_frame(&frame);
      if (ret != std::error_code{}) break;
   }
}
