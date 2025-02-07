#include "core/thread.h"

#include <cxx/linked_list.h>
#include <cxx/new.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <elf/elf.h>
#include <stdint.h>

#include "core/loader.h"
#include "core/slab.h"
#include "core/vm.h"
#include "platform/arch.h"
#include "platform/exception.h"
#include "platform/mmu.h"

using namespace core::thread;
using loader::Range;

Thread const* core::thread::current_thread = nullptr;
Thread* core::thread::current_thread_mut = nullptr;
static cxx::IntrusiveList<Thread> thread_ready_pqueue;
static int64_t thread_id_counter = 0;
constexpr Range UserStackRange{0x0000fffe'8000'0000ULL, 0x0000ffff'0000'0000ULL};
constexpr Range UserHeapRange{0x00000000'1000'0000ULL, 0x00000000'e000'0000ULL};
constexpr uint64_t UserInitrdAddress = 0x0000fffe'0000'0000ULL;

static inline Result<void> destroy_and_return(E e, Thread* thread) {
   (void)thread;
   return e;
}

void core::thread::init() {
   current_thread = nullptr;
   current_thread_mut = nullptr;
   thread_id_counter = 0;
   thread_ready_pqueue = cxx::IntrusiveList<Thread>{};
}

Result<void> core::thread::create(const char* name, elf::Parser const& image, int priority) {
   // 1a. Allocate the thread struct, and grab the address space struct out of it
   Thread* thread;
   {
      auto buf = slab::alloc<Thread>();
      if (!buf) return buf.status();
      mem::PageList l0list{};
      auto res = slab::alloc(4_KiB, 4_KiB);
      if (!res) return res.status();
      auto l0 = reinterpret_cast<platform::mmu::PageDescriptor*>(res.unwrap());
      auto pa = core::mem::traverse(reinterpret_cast<uint64_t>(l0)).phys_addr * 4_KiB;
      auto l0table_page = core::mem::phys_to_pfn(pa);
      cxx::memset(l0, 0, 4_KiB);
      l0[511] = platform::mmu::PageDescriptor{
            .valid = 1, .attr_index = 1, .ap = 0b00, .phys_addr = pa / 4_KiB, .pxn_table = 1};
      thread = new (buf.unwrap()) Thread(l0table_page, priority);
   }
   auto& aspace = thread->aspace;
   // 1b. Populate the new thread structure
   cxx::strncpy(thread->name, name, 64);
   thread->name[63] = '\0';
   thread->user_tid = thread_id_counter++;
   thread->user_pid = current_thread != nullptr ? current_thread->user_tid : -1;
   // 1c. Populate the new address space regions with the ELF sections
   uint64_t elf_end_addr = 0;
   for (auto& ph : image.get_pheaders()) {
      if (ph.p_type != PT_LOAD) continue;
      core::mem::Region::Flags flags{};
      flags.readable = 1;
      if (ph.p_flags & 1) flags.executable = 1;
      if (ph.p_flags & 0b10) flags.writable = 1;
      const Range v(ph.p_vaddr, cxx::align_up(ph.p_vaddr + ph.p_memsz, 4_KiB));
      assert(v.start == cxx::align_down(v.start, 4_KiB),
             "Program section not aligned - all sections must be page-aligned");
      const auto name = image.get_section_name(image.find_section_by_va(v.start));
      // FIXME(kevin): Allow for cached ELF regions
      auto result = aspace.add_region(name, v.start, v.end - v.start, flags);
      if (!result) return destroy_and_return(result.status(), thread);
      elf_end_addr = cxx::max(elf_end_addr, v.end);
   }
   assert(elf_end_addr < UserHeapRange.start);
   // 1d. Add the following sections to the task address space, allocating as needed
   //   - Stack, grows down, r/w
   //   - Heap, grows up, r/w
   //   - Device, shared memory, r/w
   //   - Initrd, shared memory, r
   {
      Result<core::mem::Region*> result{E::INVALID};
      result = aspace.add_region("stack", UserStackRange.start,
                                 UserStackRange.end - UserStackRange.start,
                                 core::mem::Region::Flags{.readable = 1,
                                                          .writable = 1,
                                                          .executable = 0,
                                                          .shared = 0,
                                                          .can_grow = 1,
                                                          .grows_down = 1});
      if (!result) return destroy_and_return(result.status(), thread);
      result =
            aspace.add_region("heap", UserHeapRange.start, UserHeapRange.end - UserHeapRange.start,
                              core::mem::Region::Flags{.readable = 1,
                                                       .writable = 1,
                                                       .executable = 0,
                                                       .shared = 0,
                                                       .can_grow = 1,
                                                       .grows_down = 0});
      if (!result) return destroy_and_return(result.status(), thread);
      result = aspace.add_region("initrd", UserInitrdAddress, core::mem::get_initrd_vmo(),
                                 core::mem::Region::Flags{.readable = 1,
                                                          .writable = 0,
                                                          .executable = 0,
                                                          .shared = 1,
                                                          .can_grow = 0,
                                                          .grows_down = 0});
      if (!result) return destroy_and_return(result.status(), thread);
      result = aspace.add_region(
            "device", loader::DeviceRange.start, core::mem::get_device_vmo(),
            core::mem::Region::Flags{.readable = 1, .writable = 1, .shared = 1, .is_device = 1});
      if (!result) return destroy_and_return(result.status(), thread);
   }
   // 1e. Stuff the task's register states
   thread->entry_address = image.img->e_entry;
   thread->saved_context.elr_elx = image.img->e_entry;
   thread->saved_context.sp_elx = UserStackRange.end;
   // 2. Load the new thread and switch into its address space
   switch_to(thread);
   // 3. Activate the address space mappings
   aspace.activate();
   // 4. Populate the ELF contents of the address space
   for (auto& ph : image.get_pheaders()) {
      if (ph.p_type != PT_LOAD) continue;
      const auto p_start = reinterpret_cast<uint8_t const*>(image.img) + ph.p_offset;
      const auto v_start = reinterpret_cast<void*>(ph.p_vaddr);
      cxx::memset(v_start, 0, ph.p_memsz);
      cxx::memcpy(v_start, p_start, ph.p_filesz);
   }
   return E::OK;
}

void core::thread::switch_to(Thread* other) {
   if (!other) [[unlikely]]
      panic("Root process exited!");
   current_thread = other;
   current_thread_mut = other;
   platform::arch::write_ttbr0_el1(current_thread->aspace.l0_address());
   platform::arch::flush_tlb();
}

void core::thread::schedule() {
   // When a thread yields, its priority will become the lowest, and
   // push back to the ready queue.
   current_thread_mut->state = Thread::State::CONTINUE;
   thread_ready_pqueue.push_back(current_thread_mut);
   switch_to(thread_ready_pqueue.pop_back());
}

void core::thread::exit() {
   // FIXME(frank): Destroy the current_thread
   switch_to(thread_ready_pqueue.pop_back());
}
