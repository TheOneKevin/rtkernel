#include <cxx/string.h>
#include <cxx/units.h>
#include <cxx/utility.h>
#include <elf/elf.h>
#include <libkernel/print.h>
#include <tar/tar.h>

#include "core/constants.h"
#include "core/loader.h"
#include "loader.h"
#include "platform/arch.h"
#include "platform/legacy_platform.h"
#include "platform/mmu.h"
#include "platform/platform.h"

using loader::PageList;
using loader::Range;
using platform::mmu::PageDescriptor;
using namespace loader;

/**
 * @brief Routine is implemented in assembly
 *
 * @param arg0 The argument to pass to the kernel main function
 * @param entry The virt-addr of the kernel entry point
 * @param stack The virt-addr of the kernel stack pointer
 */
extern "C" [[noreturn]]
void jump_to_kernel(uint64_t arg0, uint64_t entry, uint64_t stack);

static void dump_elf_sections(elf::Parser const& krn) {
   for (elf64_half_t i = 0; i < krn.img->e_shnum; i++) {
      libkernel::log(LL::DEBUG, "Section %13s Offset 0x%08llX Address 0x%016llX\r\n",
                     krn.get_section_name(&krn.shdr[i]), krn.shdr[i].sh_offset,
                     krn.shdr[i].sh_addr);
   }
}

static uint64_t load_kernel_elf(elf::Parser const& krn, PageList& out) {
   // 0. Define the interpretation of the ELF flags
   static char const* elf_ph_flags[] = {"---", "--X", "-W-", "-WX", "R--", "R-X", "RW-", "RWX"};

   // 1. Go through each of the program headers and load it
   for (auto& ph : krn.get_pheaders()) {
      if (ph.p_type != PT_LOAD) continue;
      // a. Grab where in the file the section is physically
      auto p_start = reinterpret_cast<uintptr_t>(krn.img) + ph.p_offset;
      // b. Interpret the permission flags
      uint8_t ap = 0b00, xn = 0;
      if (!(ph.p_flags & 1)) xn = 1;
      if ((ph.p_flags & 0b10) == 0) ap = 0b10;
      // c. Grab the virtual address the section should live in and create
      //    the mapping descriptor for it
      Range v(ph.p_vaddr, cxx::align_up(ph.p_vaddr + ph.p_memsz, 4_KiB));
      Range p(p_start, p_start + ph.p_filesz);
      PageDescriptor pd{.valid = 1, .attr_index = 1, .ap = ap, .phys_addr = 0, .pxn_table = xn};
      libkernel::log("Mapping %012s at 0x%06llX-0x%06llX to 0x%016llX-0x%016llX (%s)\r\n",
                     krn.get_section_name(krn.find_section_by_va(ph.p_vaddr)), p.start, p.end,
                     v.start, v.end, elf_ph_flags[ph.p_flags > 8 ? 0 : ph.p_flags]);
      // d. Check the section alignment constraints
      assert(v.start == cxx::align_down(v.start, 4_KiB),
             "Program section not aligned - all sections must be page-aligned");
      // e. Actually map the section now
      loader::map_create_range(v, p, pd, out);
   }
   // 2. Now return the entry virtual address
   return krn.img->e_entry;
}

extern "C" [[noreturn]]
void loader_main(void* dtb) {
   // 1a. Set up pre-kernel printing routines
   platform::legacy::gpio_init();
   platform::init_uart0();
   platform::init_uart3();
   libkernel::set_log_mask(LOADER_LOGMASK);
   // 1b. Say hello!
   libkernel::log("Hello from the loader!\r\n");
   libkernel::log("Loader ranges from 0x%08llX to 0x%08llX.\r\n", &loader_begin_, &loader_end_);
   libkernel::log("DTB is at 0x%08llX.\r\n", dtb);
   // 1c. Parse the device tree to extract the boot arguments from it
   auto bootargs = loader::get_dtb_bootargs(dtb);
   libkernel::log(LL::VERBOSE, "Default bootargs are '" DEFAULT_BOOTARGS "'\r\n");
   if (bootargs) {
      libkernel::log(LL::DEBUG, "Boot Args: %s\r\n", bootargs);
   } else {
      libkernel::log(LL::WARNING, "No boot arguments found. Using defaults.\r\n");
   }
   // 1d. Parse the default loader arguments (from CMake), then the supplied arguments
   loader::parse_bootargs(DEFAULT_BOOTARGS);
   loader::parse_bootargs(bootargs);

   // 2. Go through the initrd and find the kernel, as well as the end of the image
   libkernel::log(LL::VERBOSE, "Now dumping INITRD contents...\r\n");
   uint8_t const* initrd_end = &loader_end_;
   void const* kernel_image = nullptr;
   for (auto& file : tar::Parser{&loader_end_}) {
      if (file.size == 0) continue;
      libkernel::log(LL::VERBOSE,
                     "\r\n"
                     "     NAME = %s\r\n"
                     "     SIZE = %lld bytes\r\n"
                     " OCT_SIZE = %s\r\n"
                     "    MAGIC = %s\r\n",
                     file.header->name, file.size, file.header->size, file.header->magic);
      if (!cxx::strcmp("boot/rtkernel.elf", file.header->name)) kernel_image = file.file;
      initrd_end = file.end;
      // FIXME(kevin): Check integrity of the file, then find the kernel ELF
      // image and then load it.
   }
   initrd_end += 512 * 2;
   assert(kernel_image, "Kernel image not found in INITRD");
   libkernel::log("End of INITRD is 0x%08llX\r\n", initrd_end);

   // 3. Now bootstrap the physical memory allocator & set up initial mappings
   libkernel::log("Bootstrapping PM allocator (this may take time)\r\n");
   loader::bootstrap_pmm(cxx::align_up(reinterpret_cast<uintptr_t>(initrd_end), 4_KiB));
   libkernel::log("Configuring for and setting up initial page mappings\r\n");
   loader::bootstrap_paging();

   // 4. Parse and load the kernel ELF file
   libkernel::log("Loading and mapping kernel ELF file\r\n");
   auto parsed_elf_wrapped = elf::Parser::parse(kernel_image);
   if (!parsed_elf_wrapped) {
      panic("ELF file format invalid - failed to load.\r\n");
      platform::arch::halt();
   }
   auto parsed_elf = parsed_elf_wrapped.unwrap();
   auto entry = load_kernel_elf(parsed_elf, KernelPages);
   dump_elf_sections(parsed_elf);
   libkernel::log(LL::VERBOSE, "Kernel entry point at 0x%016llX\r\n", entry);

   // 5. Allocate the kernel stack page + guard page + zero page
   const auto stack_va = core::KernelStart - 4_KiB;
   const auto stack_pa = loader::alloc_page_phys(KernelPages);
   loader::map(stack_va - 4_KiB,
               PageDescriptor{
                     .valid = 1,
                     .attr_index = 1,
                     .ap = 0b00, // RW
                     .phys_addr = stack_pa / 4_KiB,
                     .pxn_table = 1 // Disable X
               },
               KernelPages);
   loader::map(stack_va - 8_KiB,
               PageDescriptor{.valid = 1,
                              .attr_index = 1,
                              .ap = 0b00,
                              .access_flag = 0, // Effectively cause page fault
                              .phys_addr = 0,
                              .pxn_table = 1},
               KernelPages);
   gLoaderData.zero_page_addr = loader::alloc_page_phys(KernelPages);

   // 6. Since no more pages are being allocated, we can free all the loader pages
   for (auto page : LoaderPages) page->flags = 0;

   // 7a. Enable paging now
   uint64_t sctlr = platform::arch::read_sctlr_el1();
#ifndef DISABLE_I_CACHE
   libkernel::log("Enabled I cache\r\n");
   sctlr |= (1 << 12);
#else
   libkernel::log("Disabled I cache\r\n");
#endif
#ifndef DISABLE_D_CACHE
   libkernel::log("Enabled D cache\r\n");
   sctlr |= (1 << 2);
#else
   libkernel::log("Disabled D cache\r\n");
#endif
   sctlr |= (1 << 0); // Enable MMU
   platform::arch::write_sctlr_el1(sctlr);
   libkernel::log("Hello from paging!\r\n");
   // 7b. Jump into the kernel!
   const auto arg0 = reinterpret_cast<uint64_t>(&gLoaderData);
   gLoaderData.magic = loader::LoaderData::MAGIC_VALUE;
   jump_to_kernel(arg0, entry, stack_va);
   platform::arch::halt();
}
