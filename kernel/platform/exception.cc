#include "platform/exception.h"

#include <cxx/string.h>
#include <cxx/util.h>
#include <libkernel/assert.h>
#include <libkernel/print.h>
#include <stdint.h>

#include "core/syscalls.h"
#include "core/thread.h"
#include "core/vm.h"
#include "platform/arch.h"
#include "user/syscalls.h"

using platform::exception::Frame;

static const char* const syscalls_names[] = {
      "THREAD_CREATE", "THREAD_MY_TID",  "THREAD_MY_PARENT_TID", "THREAD_YIELD", "THREAD_EXIT",
      "THREAD_SEND",   "THREAD_RECEIVE", "THREAD_REPLY",         "UNKNOWN"};

static const char* const exception_kind_names[] = {
      "Synchronous exception (current EL, SP0)", "IRQ exception (current EL, SP0)",
      "FIQ exception (current EL, SP0)", "SError exception (current EL, SP0)",
      "Synchronous exception (current EL, SPx)", "IRQ exception (current EL, SPx)",
      "FIQ exception (current EL, SPx)", "SError exception (current EL, SPx)",
      "Synchronous exception (lower EL, AArch64)", "IRQ exception (lower EL, AArch64)",
      "FIQ exception (lower EL, AArch64)", "SError exception (lower EL, AArch64)",
      "Synchronous exception (lower EL, AArch32)", "IRQ exception (lower EL, AArch32)",
      "FIQ exception (lower EL, AArch32)", "SError exception (lower EL, AArch32)",
      // Last entry is an invalid entry
      "Unknown exception class"};

//===----------------------------------------------------------------------===//
// Initializer code for exceptions
//===----------------------------------------------------------------------===//

extern "C" void* vector_table;

void platform::exception::init() {
   platform::arch::write_vbar_el1(reinterpret_cast<uintptr_t>(&vector_table));
   asm volatile("isb" ::: "memory");
   libkernel::log("Exception vector table set to 0x%016lx\r\n", &vector_table);
}

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static void dump_frame(Frame* frame) {
   // clang-format off
   for (int i = 0; i < 30; i += 4) {
      libkernel::log(
         "x%02d: 0x%016lx x%02d: 0x%016lx x%02d: 0x%016lx  x%02d: 0x%016lx\r\n",
         i, frame->x[i],
         i + 1, frame->x[i + 1],
         i + 2, frame->x[i + 2],
         i + 3, frame->x[i + 3]
      );
   }
   libkernel::log(
      "lr: 0x%016lx  elr: 0x%016lx  sp: 0x%016lx spsr: 0x%016lx\r\n",
      frame->lr, frame->elr_elx, frame->sp_elx, frame->spsr_elx
   );
   // clang-format on
}

static uint64_t dump_table_value(uint64_t va, int level) {
   using core::mem::idx_to_va;

   // 1. Calculate all the table indices from the input address
   // See Figure D8-3 Arm Architecture Reference Manual (DDI 0487)
   auto l3idx = cxx::bits<20, 12>(va);
   auto l2idx = cxx::bits<29, 21>(va);
   auto l1idx = cxx::bits<38, 30>(va);
   auto l0idx = cxx::bits<47, 39>(va);
   auto prefix = cxx::bits<63, 48>(va);

   // 2. Check VA and grab all the table addresses via recursive mappings.
   // Note: Some of these tables (except L0) may not even exist yet, so be careful.
   if (!(prefix == 0 || prefix == 0xFFFF))
      libkernel::log("The given virtual address is non-canonical!\r\n");
   auto l0 = reinterpret_cast<uint64_t*>(idx_to_va(prefix, 511, 511, 511, 511));
   auto l1 = reinterpret_cast<uint64_t*>(idx_to_va(prefix, 511, 511, 511, l0idx));
   auto l2 = reinterpret_cast<uint64_t*>(idx_to_va(prefix, 511, 511, l0idx, l1idx));
   auto l3 = reinterpret_cast<uint64_t*>(idx_to_va(prefix, 511, l0idx, l1idx, l2idx));

   // 3. Now return the value depending on the level
   switch (level) {
      case 0:
         return l0[l0idx];
      case 1:
         return l1[l1idx];
      case 2:
         return l2[l2idx];
      case 3:
         return l3[l3idx];
      default:
         return 0xDEADBEEF'CAFEBABE;
   }
}

static void parse_mmu_abort_iss(uint64_t iss, bool is_data_abort, bool lower_el) {
   const auto is_far_valid = (cxx::bits<10, 10>(iss) == 0);
   const auto read_or_write = cxx::bits<6, 6>(iss) == 0b0 ? "read" : "write";
   const auto dfsc = cxx::bits<5, 0>(iss);
   const auto far = platform::arch::read_far_el1();

   const char* lower_el_msg = lower_el ? " (from Lower EL)" : "";
   const char* abort_type_msg = is_data_abort ? "Data Abort" : "Instruction Abort";
   libkernel::log("!! %s Exception%s !!\r\n", abort_type_msg, lower_el_msg);
   if (is_far_valid) libkernel::log("FAR_ELx: 0x%016lx\r\n", far);
   libkernel::log("Failed on memory %s\r\n", read_or_write);

   // Parse the DFSC field of the ISS and dump the reason
   const auto dfsc_hi = cxx::bits<5, 2>(dfsc);
   const auto dfsc_lo = cxx::bits<1, 0>(dfsc);
   const char* msg = "Unhandled";
   bool level = true;

   // clang-format off
   // 1. Parse the HI bits, the LO bits will have the fault level
   switch (dfsc_hi) {
      case 0b0000: msg = "Address size fault"; break;
      case 0b0001: msg = "Translation fault"; break;
      case 0b0010: msg = "Access flag fault"; break;
      case 0b0011: msg = "Permission fault"; break;
      case 0b0101: msg = "Synchronous External abort"; break;
      case 0b0111: msg = "Synchronous parity or ECC error"; break;
      case 0b1001: msg = "Granule Protection Fault"; break;
      default: level = false; break;
   }
   // 2. For reasons with NO level, parse the whole DFSC field
   switch (dfsc) {
      case 0b010000: msg = "Synchronous External abort, no level"; break;
      case 0b010001: msg = "Synchronous Tag Check Fault"; break;
      case 0b100001: msg = "Alignment fault"; break;
      case 0b011000: msg = "Synchronous parity or ECC error"; break;
      case 0b101000: msg = "Granule Protection Fault"; break;
      case 0b110000: msg = "TLB conflict abort"; break;
   }
   // clang-format on

   // Now we may print out the reason
   const char* fmt = level ? "Reason: %s (level %d)\r\n" : "Reason: %s\r\n";
   libkernel::log(fmt, msg, dfsc_lo);

   // Special cases to dump more data
   if (is_far_valid) {
      if (dfsc_hi == 0 || dfsc_hi == 0b0001) {
         libkernel::log("Table value: 0x%016lx\r\n", dump_table_value(far, level));
      }
      if (dfsc == 0b010000) {
         const auto pd = core::mem::traverse(far);
         const auto pa = pd.phys_addr * 4_KiB;
         libkernel::log("Phys Addr: 0x%lx\r\n", pa);
      }
   }
}

[[noreturn]] static void handle_error(Frame* frame) {
   const auto esr_el1 = platform::arch::read_esr_el1();
   const auto ec = cxx::bits<31, 26>(esr_el1);
   const auto iss = cxx::bits<24, 0>(esr_el1);
   const auto iss2 = cxx::bits<55, 32>(esr_el1);
   const auto il = cxx::bits<25, 25>(esr_el1);
   libkernel::log("ESR_EL1: 0x%016lx\r\n", esr_el1);
   libkernel::log("EC: 0x%x, ISS: 0x%x, ISS2: 0x%x, IL: %d\r\n", ec, iss, iss2, il);

   switch (ec) {
      case 0b100000:
         parse_mmu_abort_iss(iss, false, true);
         break;
      case 0b100001:
         parse_mmu_abort_iss(iss, false, false);
         break;
      case 0b100100:
         parse_mmu_abort_iss(iss, true, true);
         break;
      case 0b100101:
         parse_mmu_abort_iss(iss, true, false);
         break;
      default:
         libkernel::log("Unhandled error code.\r\n");
         break;
   }

   // Dump the exception register frame now
   dump_frame(frame);
   platform::arch::halt();
}

static void syscall_handler(uint16_t raw_id, Frame* frame) {
   using namespace core::syscalls;
   using ID = user::syscalls::ID;

   uint16_t max_syscall_idx = 8;
   libkernel::log("[Thread %lld] System call: %s\r\n", core::thread::current_thread()->user_tid,
                  syscalls_names[cxx::min(raw_id, max_syscall_idx)]);

   if (raw_id >= static_cast<uint16_t>(ID::TOTAL_SYSCALL_COUNT)) {
      // FIXME(kevin): Invalid system call
      return;
   }

   // Current thread is not running
   core::thread::current_set_ready();

   switch (static_cast<ID>(raw_id)) {
      case ID::THREAD_CREATE:
         create(frame->x[0], frame->x[1]);
         break;
      case ID::THREAD_MY_TID:
         my_tid();
         break;
      case ID::THREAD_MY_PARENT_TID:
         my_parent_id();
         break;
      case ID::THREAD_YIELD:
         yield();
         break;
      case ID::THREAD_EXIT:
         exit();
         break;
      case ID::THREAD_SEND:
         send((int)frame->x[0], (const char*)frame->x[1], (int)frame->x[2], (char*)frame->x[3],
              (int)frame->x[4]);
         break;
      case ID::THREAD_RECEIVE:
         receive((int*)frame->x[0], (char*)frame->x[1], (int)frame->x[2]);
         break;
      case ID::THREAD_REPLY:
         reply((int)frame->x[0], (void*)frame->x[1], (int)frame->x[2]);
         break;
      default:
         break;
   }

   // preemptive scheduling
   core::thread::schedule();
}

//===----------------------------------------------------------------------===//
// Extern "C" exception handlers (referenced in assembly)
//===----------------------------------------------------------------------===//

extern "C" void cpp_lower_sync_exc_handler(Frame* frame) {
   const char* kind_name = exception_kind_names[8];
   libkernel::log("%s\r\n", kind_name);

   // Grab the exception state from the ESR_EL1 register
   const auto esr = platform::arch::read_esr_el1();
   const auto ec = cxx::bits<31, 26>(esr);
   const auto iss = cxx::bits<24, 0>(esr);

   if (ec == 0b010101) [[likely]] {
      // Before dispatching the system call handlers, save the thread context
      core::thread::save_thread_state(frame);
      syscall_handler(iss, frame);
      // After dispatching the system call handlers, restore the thread context
      core::thread::restore_thread_state(frame);
      return;
   }

   // Decode the exception based off the EC
   handle_error(frame);
}

extern "C" [[noreturn]] void cpp_illegal_exc_handler(Frame* frame, uint64_t kind_code) {
   const char* kind_name = exception_kind_names[cxx::min(kind_code, 16UL)];
   libkernel::log("%s\r\n", kind_name);
   handle_error(frame);
}
