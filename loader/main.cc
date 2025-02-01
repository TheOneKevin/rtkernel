#include <cxx/string.h>
#include <cxx/units.h>
#include <cxx/util.h>
#include <elf/elf.h>
#include <libkernel/stdio.h>
#include <tar/tar.h>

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
extern "C" [[noreturn]] void jump_to_kernel(uint64_t arg0, uint64_t entry, uint64_t stack);

namespace platform {
   platform::regs::MemoryMap PeripheralMemoryMap;
}

static uint64_t load_kernel_elf(elf::Parser& krn, PageList& out) {
   // 1. Go through each of the program headers and load it
   for (auto& ph : krn.get_pheaders()) {
      if (ph.p_type != PT_LOAD) continue;
      // a. Grab where in the file the section is physically
      auto p_start = reinterpret_cast<uintptr_t>(krn.img) + ph.p_offset;
      // b. Grab the virtual address the section should live in and create
      //    the mapping descriptor for it
      // FIXME(kevin): Permissions are in ph.p_flags
      Range v(ph.p_vaddr, cxx::align_up(ph.p_vaddr + ph.p_memsz, 4_KiB));
      Range p(p_start, p_start + ph.p_filesz);
      PageDescriptor pd{.valid = 1, .attr_index = 1, .ap = 0b00, .phys_addr = 0};
      libkernel::log("Mapping section 0x%016llX - 0x%016llX to 0x%08llX - 0x%08llX (%d)\r\n",
                     v.start,
                     v.end,
                     p.start,
                     p.end,
                     ph.p_flags);
      // c. Check the section alignment constraints
      assert(v.start == cxx::align_down(v.start, 4_KiB),
             "Program section not aligned - all sections must be page-aligned");
      // d. Actually map the section now
      loader::map_create_range(v, p, pd, out);
   }
   // 2. Now return the entry virtual address
   return krn.img->e_entry;
}

[[maybe_unused]] static void dump_elf_sections(elf::Parser& krn) {
   auto img = krn.img;
   auto shdr = krn.shdr;
   auto sh_offset = shdr[img->e_shstrndx].sh_offset;
   auto sh_str = (char*)((uintptr_t)img + sh_offset);
   for (elf64_half_t i = 0; i < img->e_shnum; i++) {
      auto name = sh_str + shdr[i].sh_name;
      if (name[0] == 0) libkernel::out("> .null\r\n");
      libkernel::out("> %s\r\n", name);
   }
}

extern "C" [[noreturn]] void loader_main() {
   // 1. Set up pre-kernel printing routines
   platform::legacy::gpio_init();
   platform::legacy::uart_config_and_enable(1);
   libkernel::log("Hello from the loader!\r\n");
   libkernel::log("Loader ranges from 0x%08llX to 0x%08llX.\r\n", &loader_begin_, &loader_end_);
   libkernel::log("Now dumping INITRD contents...\r\n---\r\n");
   // 2. Go through the initrd and find the kernel, as well as the end of the image
   uint8_t const* initrd_end = &loader_end_;
   void const* kernel_image = nullptr;
   for (auto& file : tar::Parser{&loader_end_}) {
      libkernel::log(
            "     NAME = %s\r\n"
            "     SIZE = %lld bytes\r\n"
            " OCT_SIZE = %s\r\n"
            "    MAGIC = %s\r\n"
            "---\r\n",
            file.header->name,
            file.size,
            file.header->size,
            file.header->magic);
      if (!cxx::strcmp("rtkernel.elf", file.header->name)) kernel_image = file.file;
      initrd_end = static_cast<uint8_t const*>(file.file) + file.size;
      // FIXME(kevin): Check integrity of the file, then find the kernel ELF
      // image and then load it.
   }
   initrd_end += 512 * 2;
   libkernel::log("End of INITRD dump\r\n");
   // 3. Now bootstrap the physical memory allocator & set up initial mappings
   libkernel::log("Bootstrapping PM allocator\r\n");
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
   libkernel::log("Kernel entry point at 0x%016llX\r\n", entry);
   // 5. Allocate the kernel stack page + guard page + zero page
   const auto stack_va = loader::KernelStart - 4_KiB;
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
   platform::arch::write_sctlr_el1(1);
   libkernel::log("Hello from paging!\r\n");
   // 7b. Jump into the kernel!
   const auto arg0 = reinterpret_cast<uint64_t>(&gLoaderData);
   gLoaderData.magic = loader::LoaderData::MAGIC_VALUE;
   jump_to_kernel(arg0, entry, stack_va);
   platform::arch::halt();
}
