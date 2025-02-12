#include <cxx/new.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <libkernel/assert.h>
#include <libkernel/print.h>
#include <tar/tar.h>

#include "core/constants.h"
#include "core/loader.h"
#include "core/slab.h"
#include "core/thread.h"
#include "core/vm.h"
#include "platform/arch.h"

#include "platform/platform.h"

static loader::LoaderData gLoaderData;

[[noreturn]]
static void jump_to_el1(uint64_t entry, uint64_t sp) {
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

extern "C" [[noreturn]]
void kernel_main(loader::LoaderData& args) {
   libkernel::log("Hello from the kernel!\r\n");

   // 1. Save the data passed in by the loader using the copy constructor
   assert(args.magic == loader::LoaderData::MAGIC_VALUE, "Loader data is corrupted");
   gLoaderData = loader::LoaderData{args};
   libkernel::set_log_mask(gLoaderData.kernel_log_mask);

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
   core::slab::init();
   core::thread::init();
   libkernel::log("Done!\r\n");

   platform::arch::enable_interrupts();
   platform::PeripheralMemoryMap.GICD.GICD_CTLR.replace(0x01);
   platform::PeripheralMemoryMap.GICC.GICC_CTLR.replace(0x01);

   uint32_t offset_97 = 97 % 32;
   uint32_t offset_99 = 99 % 32;
   uint32_t isenabler_val = platform::PeripheralMemoryMap.GICD.GICD_ISENABLER3.val();
   isenabler_val |= ((0x01 << offset_97) | (0x01 << offset_99));
   platform::PeripheralMemoryMap.GICD.GICD_ISENABLER3.replace(isenabler_val);

   offset_97 = (97 % 4) * 8;
   offset_99 = (99 % 4) * 8;
   uint32_t itargetsr_val = platform::PeripheralMemoryMap.GICD.GICD_ITARGETSR24.val();
   itargetsr_val &= ~((0xff << offset_97) | (0xff << offset_99));
   itargetsr_val |= ((0x01 << offset_97) | (0x01 << offset_99));
   platform::PeripheralMemoryMap.GICD.GICD_ITARGETSR24.replace(itargetsr_val);

   uint32_t curr_time = platform::PeripheralMemoryMap.SysTimer.CLO.val();
   libkernel::log("Current time: %d\r\n", curr_time);
   platform::PeripheralMemoryMap.SysTimer.C1.replace(curr_time + 3000000);

   // 4. Go through the INITRD and parse the TAR & ELF files
   libkernel::log("Looking for %s in INITRD...\r\n", gLoaderData.init_image);
   auto rd = reinterpret_cast<void*>(gLoaderData.initrd_range.start + core::KernelOffset);
   const char* init_file_name = nullptr;
   void* init_file_ptr = nullptr;
   for (auto& file : tar::Parser{rd}) {
      if (!cxx::strcmp(file.header->name, gLoaderData.init_image)) {
         init_file_ptr = file.file;
         init_file_name = file.header->name;
         break;
      }
   }
   assert(init_file_ptr, "Cannot find init binary");
   libkernel::log("Found the userspace init binary\r\n");

   // 5. Create the init thread and jump to userspace
   auto thread_result = core::thread::create(init_file_name, init_file_ptr, 1);
   assert(thread_result, "Cannot create the init thread");
   core::thread::schedule();
   libkernel::log("Init thread %d created successfully\r\n", thread_result.unwrap());
   auto entry = core::thread::get_current_thread()->entry_address;
   auto sp = core::thread::get_current_thread()->saved_context.sp_elx;
   jump_to_el1(entry, sp);

   // In case the jump fails, the system will panic
   panic("Failed to jump to usersace! Halting now...\r\n");
}
