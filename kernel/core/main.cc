#include <cxx/new.h>
#include <cxx/units.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>

#include "core/loader.h"
#include "core/vm.h"
#include "core/thread.h"
#include "platform/arch.h"

static loader::LoaderData gLoaderData;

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

extern "C" [[noreturn]] void kernel_main(loader::LoaderData& args) {
   libkernel::log("Hello from the kernel!\r\n");
   // 1. Save the data passed in by the loader using the copy constructor
   assert(args.magic == loader::LoaderData::MAGIC_VALUE, "Loader data is corrupted");
   gLoaderData = loader::LoaderData{args};
   // 2. We need to clean up the loader's mess
   libkernel::log("Freeing loader resources and reverting mappings...\r\n");
   // a) Free loader pages + rebuild the PFN DB + init PFN allocator
   core::mem::init(gLoaderData);
   // b) Unmap all of the loader pages
   platform::arch::write_ttbr0_el1(gLoaderData.zero_page_addr);
   platform::arch::flush_tlb();
   // 3. Initialize the rest of the kernel here
   libkernel::log("Starting kernel initialization...\r\n");
   platform::exception::init();
   core::thread::init();
   // 4. Hand-off to the first user thread!
   libkernel::log("Hand-off to user process now...\r\n");
   // auto thread = new core::thread::Thread("root thread", 0x80000, 5);
   // core::thread::create(*thread, false);
   // jump_to_el1(thread->entry_address, thread->saved_context.sp_elx);
   (void) jump_to_el1;
   panic("Failed to jump to usersace! Halting now...\r\n");
}
