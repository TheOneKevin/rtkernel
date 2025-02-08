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

// Only exposed in the inline functions
namespace core::thread {
   Thread* thread_pool_head;
   Thread* current_thread_mut;
   cxx::IntrusiveList<Thread> thread_freelist;
   cxx::IntrusiveList<Thread> thread_ready_queue[MaxPriorityNum];
} // namespace core::thread

constexpr uint64_t UserInitrdAddress = 0x0000fffe'0000'0000ULL;
constexpr Range UserStackRange{0x0000fffe'8000'0000ULL, 0x0000ffff'0000'0000ULL};
constexpr Range UserHeapRange{0x00000000'1000'0000ULL, 0x00000000'e000'0000ULL};

Thread::Thread(mem::Page* l0, uint64_t priority)
      : cxx::IntrusiveListNode<Thread>{},
        user_tid{-1},
        user_pid{-1},
        priority{priority},
        state{State::NEW},
        entry_address{0},
        saved_context{},
        aspace{l0},
        image_ptr{nullptr} {}

static inline Result<int64_t> destroy_and_return(E err, Thread* thread) {
   // FIXME(frank): Do we need anything other than putting the thread back to freelist?
   thread_freelist.push_back(thread);
   return err;
}

void core::thread::init() {
   current_thread_mut = nullptr;
   auto thread_pool_r = slab::alloc<Thread[MaxThreadsNum]>();
   assert(thread_pool_r, "Failed to allocate thread pool");
   thread_pool_head = reinterpret_cast<Thread*>(thread_pool_r.unwrap());

   for (int i = 0; i < MaxPriorityNum; ++i) {
      thread_freelist.push_back(thread_pool_head + i);
   }
   libkernel::log("Thread pool initialized with %d threads\r\n", MaxThreadsNum);
}

Result<int64_t> core::thread::create(const char* name, void* image_ptr, int priority) {
   if (priority < 0 || priority >= MaxPriorityNum) return E::INVALID_ARGUMENT;

   // 1. Parse the ELF image
   auto image_r = elf::Parser::parse(image_ptr);
   assert(image_r, "Cannot parse the init ELF file, is it corrupted?");
   elf::Parser image = image_r.unwrap();

   // 2a. Allocate the thread struct, and grab the address space struct out of it
   Thread* thread;
   {
      mem::PageList l0list{};
      auto res = slab::alloc(4_KiB, 4_KiB);
      if (!res) return res.status();
      auto l0 = reinterpret_cast<platform::mmu::TableDescriptor*>(res.unwrap());
      auto pfn = core::mem::traverse(reinterpret_cast<uint64_t>(l0)).phys_addr;
      auto l0table_page = core::mem::phys_to_pfn(pfn * 4_KiB);
      cxx::memset(l0, 0, 4_KiB);
      l0[511] = platform::mmu::UnifyDescriptors(
            platform::mmu::TableDescriptor{.valid = 1, .table_phys_addr = pfn});
      thread = thread_freelist.pop_front();
      if (!thread) return E::OUT_OF_MEMORY;
      new ((void*)thread) Thread(l0table_page, priority);
   }
   auto& aspace = thread->aspace;

   // 2b. Populate the new thread structure
   int64_t new_tid = thread - thread_pool_head;
   cxx::strncpy(thread->name, name, 64);
   thread->name[63] = '\0';
   thread->user_tid = new_tid;
   thread->user_pid = current_thread_mut != nullptr ? current_thread_mut->user_tid : -1;

   // 2c. Populate the new address space regions with the ELF sections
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

   // 2d. Add the following sections to the task address space, allocating as needed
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

   // 2e. Stuff the task's register states
   thread->entry_address = image.img->e_entry;
   thread->saved_context.elr_elx = image.img->e_entry;
   thread->saved_context.sp_elx = UserStackRange.end;
   thread->image_ptr = image_ptr;

   // 3. Add the thread to the ready queue and schedule for the next thread
   thread_ready_queue[priority].push_back(thread);
   return new_tid;
}

void core::thread::schedule() {
   // Find the first thread from the highest-priority non-empty queue
   Thread* next_thread = nullptr;
   for (int i = 0; i < MaxPriorityNum; ++i) {
      if (thread_ready_queue[i].empty()) continue;
      next_thread = thread_ready_queue[i].first();
      break;
   }

   if (!next_thread) {
      libkernel::log("No more threads to run, halting...\r\n");
      platform::arch::halt();
   } else if (next_thread == current_thread_mut) {
      // If the next thread is the same as the current one, do nothing
      return;
   }
   assert(next_thread->state != Thread::INVALID, "Try to schedule an invalid thread");

   // If the next thread is NEW (just created), we need to populate the address space
   if (next_thread->state == Thread::NEW) {
      // Continue the steps from thread::create
      auto image_r = elf::Parser::parse(next_thread->image_ptr);
      assert(image_r, "Cannot parse the init ELF file, is it corrupted?");
      elf::Parser image = image_r.unwrap();

      current_thread_mut = next_thread;
      platform::arch::write_ttbr0_el1(current_thread_mut->aspace.l0_address());
      platform::arch::flush_tlb();

      // 4. Activate the address space mappings
      current_thread_mut->aspace.activate();
      // 5. Populate the ELF contents of the address space
      for (auto& ph : image.get_pheaders()) {
         if (ph.p_type != PT_LOAD) continue;
         const auto p_start = reinterpret_cast<uint8_t const*>(image.img) + ph.p_offset;
         const auto v_start = reinterpret_cast<void*>(ph.p_vaddr);
         cxx::memset(v_start, 0, ph.p_memsz);
         cxx::memcpy(v_start, p_start, ph.p_filesz);
      }

   } else {
      current_thread_mut = next_thread;
      platform::arch::write_ttbr0_el1(current_thread_mut->aspace.l0_address());
      platform::arch::flush_tlb();
   }

   // Mark it as running
   current_thread_mut->state = Thread::RUNNING;
   libkernel::log("Switching to thread %s (TID: %d, PID: %d)\r\n", current_thread_mut->name,
                  current_thread_mut->user_tid, current_thread_mut->user_pid);
}
