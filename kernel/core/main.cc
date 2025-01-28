#include <cxx/new.h>
#include <cxx/units.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>

#include "core/pmm.h"
#include "core/thread.h"
#include "platform/arch.h"
#include "platform/platform.h"

extern "C" void userspace_entry();

[[noreturn]] static void jump_to_el1(uint64_t entry, uint64_t sp) {
   // Set the stack pointer for EL0
   platform::arch::write_sp_el0(sp);
   // Clear the lower 4 bits of SPSR_EL1 => Switch to EL0 on eret
   // NOTE(kevin): We want to overwrite the entire SPSR register because in
   // real hardware, this is filled with garbage. This was a nightmare.
   platform::arch::write_spsr_el1(0);
   // Set the ELR_EL1 to the entry point of the userspace program
   platform::arch::write_elr_el1(entry);
   // Jump!
   asm volatile("eret");
   // This is needed for the compiler to not complain about missing return
   __builtin_unreachable();
}

extern "C" [[noreturn]] void kernel_main() {
   platform::init();
   libkernel::log("Hello from the kernel!\r\n");
   // Do more kernel bootstrapping here
   core::pmm::init();
   core::thread::init();
   // Placement-new the thread structure
   auto thread = new (core::pmm::alloc_page())
         core::thread::Thread("root thread", reinterpret_cast<uint64_t>(userspace_entry), 5);
   // Create the first thread with priority 5 (smaller number means higher priority)
   core::thread::create(*thread, false);
   // Jump to the userspace!
   jump_to_el1(thread->entry_address, thread->saved_context.sp_elx);
   // Ensure we never return
   panic("Failed to jump to usersace! Halting now...\r\n");
}
