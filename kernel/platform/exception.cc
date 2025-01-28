#include "platform/exception.h"

#include <stdint.h>
#include <cxx/string.h>
#include <cxx/util.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>

#include "core/thread.h"
#include "core/syscalls.h"
#include "platform/arch.h"
#include "user/syscalls.h"

using platform::exception::Frame;

extern "C" void* vector_table;

void platform::exception::init() {
   platform::arch::write_vbar_el1(reinterpret_cast<uint64_t>(&vector_table));
   asm volatile("isb");
}

static void dump_frame(Frame* frame) {
   for (int i = 0; i < 30; i += 4) {
      libkernel::log("x%d: 0x%016lx  x%d: 0x%016lx  x%d: 0x%016lx  x%d: 0x%016lx\n",
                     i,
                     frame->x[i],
                     i + 1,
                     frame->x[i + 1],
                     i + 2,
                     frame->x[i + 2],
                     i + 3,
                     frame->x[i + 3]);
   }
   libkernel::log("lr: 0x%016lx  elr: 0x%016lx  sp: 0x%016lx  spsr: 0x%016lx\r\n",
                  frame->lr,
                  frame->elr_elx,
                  frame->sp_elx,
                  frame->spsr_elx);
}

static void syscall_handler(uint16_t raw_id) {
   using user::SystemCallId;
   using namespace core::syscalls;
   if (raw_id >= static_cast<uint16_t>(SystemCallId::TOTAL_SYSCALL_COUNT)) {
      // FIXME(kevin): Invalid system call
   }

   auto& frame = core::thread::get_context();
   int64_t ret_val = 0;

   switch (static_cast<SystemCallId>(raw_id)) {
      case SystemCallId::THREAD_CREATE:
         ret_val = Create(frame.x[0], reinterpret_cast<uint64_t>(frame.x[1]));
         break;
      case SystemCallId::THREAD_EXIT:
         Exit();
         break;
      case SystemCallId::THREAD_YIELD:
         Yield();
         break;
      case SystemCallId::THREAD_MY_TID:
         ret_val = MyTid();
         break;
      case SystemCallId::THREAD_MY_PARENT_TID:
         ret_val = MyParentTid();
         break;
      default:
         break;
   }

   frame.x[0] = ret_val;
}

extern "C" void sync_exception_handler(Frame* frame) {
   // Grab the exception state from the ESR_EL1 register
   const auto esr = platform::arch::read_esr_el1();
   const auto ec = cxx::bits<31, 26>(esr);
   const auto iss = cxx::bits<24, 0>(esr);
   libkernel::log("ESR_EL1: 0x%016lx, EC: 0x%02x, ISS: 0x%08x\r\n", esr, ec, iss);

   // Before dispatching the system call handlers, save the thread context
   core::thread::save_thread_state(frame);

   // Decode the exception based off the EC
   switch (ec) {
      case 0b010101: {
         syscall_handler(iss);
         break;
      }
      default:
         libkernel::err("Unhandled Exception. Dumping the frame:\r\n");
         dump_frame(frame);
         // panic("Unhandled Exception");
         break;
   }

   // After dispatching the system call handlers, restore the thread context
   core::thread::restore_thread_state(frame);
}
