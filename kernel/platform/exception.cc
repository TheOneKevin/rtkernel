#include "platform/exception.h"

#include <cxx/string.h>
#include <cxx/util.h>
#include <libkernel/assert.h>
#include <libkernel/print.h>
#include <stdint.h>

#include "core/syscalls.h"
#include "core/thread.h"
#include "platform/arch.h"
#include "user/syscalls.h"

using platform::exception::Frame;

extern "C" void* vector_table;

enum ExceptionKind {
   SYNC_CURRENT_EL_SP0 = 0,
   IRQ_CURRENT_EL_SP0,
   FIQ_CURRENT_EL_SP0,
   SERR_CURRENT_EL_SP0,

   SYNC_CURRENT_EL_SPX = 4,
   IRQ_CURRENT_EL_SPX,
   FIQ_CURRENT_EL_SPX,
   SERR_CURRENT_EL_SPX,

   SYNC_LOWER_EL_AARCH64 = 8,
   IRQ_LOWER_EL_AARCH64,
   FIQ_LOWER_EL_AARCH64,
   SERR_LOWER_EL_AARCH64,

   SYNC_LOWER_EL_AARCH32 = 12,
   IRQ_LOWER_EL_AARCH32,
   FIQ_LOWER_EL_AARCH32,
   SERR_LOWER_EL_AARCH32,
};

inline const char* get_exception_class_name(ExceptionKind kind) {
   switch (kind) {
      case SYNC_CURRENT_EL_SP0:
         return "Synchronous exception (current EL, SP0)";
      case IRQ_CURRENT_EL_SP0:
         return "IRQ exception (current EL, SP0)";
      case FIQ_CURRENT_EL_SP0:
         return "FIQ exception (current EL, SP0)";
      case SERR_CURRENT_EL_SP0:
         return "SError exception (current EL, SP0)";
      case SYNC_CURRENT_EL_SPX:
         return "Synchronous exception (current EL, SPx)";
      case IRQ_CURRENT_EL_SPX:
         return "IRQ exception (current EL, SPx)";
      case FIQ_CURRENT_EL_SPX:
         return "FIQ exception (current EL, SPx)";
      case SERR_CURRENT_EL_SPX:
         return "SError exception (current EL, SPx)";
      case SYNC_LOWER_EL_AARCH64:
         return "Synchronous exception (lower EL, AArch64)";
      case IRQ_LOWER_EL_AARCH64:
         return "IRQ exception (lower EL, AArch64)";
      case FIQ_LOWER_EL_AARCH64:
         return "FIQ exception (lower EL, AArch64)";
      case SERR_LOWER_EL_AARCH64:
         return "SError exception (lower EL, AArch64)";
      case SYNC_LOWER_EL_AARCH32:
         return "Synchronous exception (lower EL, AArch32)";
      case IRQ_LOWER_EL_AARCH32:
         return "IRQ exception (lower EL, AArch32)";
      case FIQ_LOWER_EL_AARCH32:
         return "FIQ exception (lower EL, AArch32)";
      case SERR_LOWER_EL_AARCH32:
         return "SError exception (lower EL, AArch32)";
      default:
         return "Unknown exception class";
   }
}

struct ExceptionStates {
   Frame* frame;
   ExceptionKind kind;
   uint64_t current_el;
   uint64_t esr;
   uint64_t ec;
   uint64_t iss;
   uint64_t iss2;
   uint64_t il;
};

void platform::exception::init() {
   platform::arch::write_vbar_el1(reinterpret_cast<uintptr_t>(&vector_table));
   asm volatile("isb" ::: "memory");
}

static void dump_frame(Frame* frame) {
   for (int i = 0; i < 30; i += 4) {
      libkernel::log("x%d: 0x%016lx  x%d: 0x%016lx  x%d: 0x%016lx  x%d: 0x%016lx\n", i, frame->x[i],
                     i + 1, frame->x[i + 1], i + 2, frame->x[i + 2], i + 3, frame->x[i + 3]);
   }
   libkernel::log("lr: 0x%016lx  elr: 0x%016lx  sp: 0x%016lx  spsr: 0x%016lx\r\n", frame->lr,
                  frame->elr_elx, frame->sp_elx, frame->spsr_elx);
}

static uint64_t syscall_handler(uint16_t raw_id, Frame* frame) {
   using namespace core::syscalls;
   using ID = user::syscalls::ID;

   if (raw_id >= static_cast<uint16_t>(ID::TOTAL_SYSCALL_COUNT)) {
      // FIXME(kevin): Invalid system call
   }

   uint64_t ret_val = 0xDEADBEEF'CAFEBABE;
   switch (static_cast<ID>(raw_id)) {
      case ID::THREAD_CREATE:
         ret_val = Create(frame->x[0], frame->x[1]);
         break;
      case ID::THREAD_EXIT:
         Exit();
         break;
      case ID::THREAD_YIELD:
         Yield();
         break;
      case ID::THREAD_MY_TID:
         ret_val = MyTid();
         break;
      case ID::THREAD_MY_PARENT_TID:
         ret_val = MyParentTid();
         break;
      // FIXME(frank): Add Send, Receive, and Reply
      default:
         break;
   }
   return ret_val;
}

static void lower_sync_exception_handler(ExceptionStates states) {
   // Before dispatching the system call handlers, save the thread context
   core::thread::save_thread_state(states.frame);

   // Decode the exception based off the EC
   switch (states.ec) {
      case 0b010101: {
         auto& curr_frame = core::thread::get_context();
         auto syscall_ret = syscall_handler(states.iss, states.frame);
         curr_frame.x[0] = syscall_ret;
         break;
      }
      default:
         libkernel::err("Unhandled error code. Dumping the frame:\r\n");
         dump_frame(states.frame);
         panic("Unhandled Exception");
         break;
   }

   // After dispatching the system call handlers, restore the thread context
   core::thread::restore_thread_state(states.frame);
}

static void current_sync_exception_handler(ExceptionStates states) {
   switch (states.ec) {
      case 0b100101: {
         const auto is_far_valid = (cxx::bits<10, 10>(states.iss) == 0);
         const auto read_or_write = cxx::bits<6, 6>(states.iss) == 0b0 ? "read" : "write";
         const auto dfsc = cxx::bits<5, 0>(states.iss);
         const auto far = platform::arch::read_far_el1();

         libkernel::log("Exception type: Data Abort. Details:\r\n");
         libkernel::log("   Read or write: %s\r\n", read_or_write);

         if (is_far_valid) {
            libkernel::log("   FAR_ELx: 0x%016lx\r\n", far);
         } else {
            libkernel::log("   FAR_ELx is not valid\r\n");
         }

         if (dfsc < 0b000100) {
            libkernel::log("   Caused by: Address size fault (level %d)\r\n", dfsc - 0b000000);
         } else if (dfsc < 0b001001) {
            libkernel::log("   Caused by: Translation fault (level %d)\r\n", dfsc - 0b000100);
         } else if (dfsc >= 0b001001 && dfsc <= 0b001011) {
            libkernel::log("   Caused by: Access flag fault (level %d)\r\n", dfsc - 0b001001 + 1);
         } else {
            libkernel::log("   Unknown fault status code: 0x%02x\r\n", dfsc);
         }

         libkernel::log("Dumping the frame:\r\n");
         dump_frame(states.frame);
         panic("Data Abort exception");
         break;
      }
      default:
         libkernel::err("Unhandled error code. Dumping the frame:\r\n");
         dump_frame(states.frame);
         panic("Unhandled Exception");
         break;
   }
}

extern "C" void cpp_exception_handler(Frame* frame, uint64_t kind_code) {
   const ExceptionKind kind = static_cast<ExceptionKind>(kind_code);
   const char* kind_name = get_exception_class_name(kind);
   libkernel::log("Exception captured, Kind: %s\r\n", kind_name);

   if (kind < SYNC_CURRENT_EL_SPX) {
      libkernel::err("Unhandled exception kind. Dumping the frame:\r\n");
      dump_frame(frame);
      panic("Unhandled Exception");
   }

   uint64_t esr = 0;
   const auto current_el = platform::arch::read_current_el();
   libkernel::log("Current EL: EL%d\r\n", current_el);

   // Currently only support handling exceptions at EL1
   if (current_el == 1) {
      esr = platform::arch::read_esr_el1();
   } else {
      libkernel::err("Unsupported exception handling at the current EL level\r\n");
      panic("Unhandled Exception");
   }

   const auto ec = cxx::bits<31, 26>(esr);
   const auto iss = cxx::bits<24, 0>(esr);
   const auto iss2 = cxx::bits<55, 32>(esr);
   const auto il = cxx::bits<25, 25>(esr);

   libkernel::log("ESR_EL1: 0x%016lx\r\n", esr);
   libkernel::log("EC: 0x%02x, ISS: 0x%08x, ISS2: 0x%08x, IL: %d\r\n", ec, iss, iss2, il);

   ExceptionStates states{frame, static_cast<ExceptionKind>(kind), current_el, esr, ec, iss, iss2,
                          il};

   switch (kind) {
      case SYNC_CURRENT_EL_SPX:
         current_sync_exception_handler(states);
         break;
      case SYNC_LOWER_EL_AARCH64:
         lower_sync_exception_handler(states);
         break;
      default:
         libkernel::err("Unhandled exception kind. Dumping the frame:\r\n");
         dump_frame(frame);
         panic("Unhandled Exception");
   }
}
