#include "core/thread.h"

#include <cxx/linked_list.h>
#include <cxx/new.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <elf/elf.h>

#include "core/constants.h"
#include "core/loader.h"
#include "core/slab.h"
#include "core/vm.h"
#include "elf/sysv_elf_abi.h"
#include "libkernel/assert.h"
#include "libkernel/status.h"
#include "platform/arch.h"
#include "platform/exception.h"
#include "platform/mmu.h"

using namespace core::thread;
using loader::Range;

namespace core::thread {
   Thread* current_thread = nullptr;
} // namespace core::thread

static Thread* thread_pool = nullptr;
static cxx::IntrusiveList<Thread> thread_freelist;
static cxx::IntrusiveList<Thread> thread_ready_queue[MaxPriorityNum];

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

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static const char* thread_state_names[] = {"INVALID", "NEW", "READY", "RUNNING", "WAITING"};

static inline Result<int64_t> destroy_and_return(E err, Thread* thread) {
   // FIXME(frank): Do we need anything other than putting the thread back to freelist?
   thread_freelist.push_back(thread);
   return err;
}

static void change_aspace_to(Thread* thread) {
   platform::arch::write_ttbr0_el1(thread->aspace.l0_address());
   platform::arch::write_tpidr_el0(thread->tls_address);
   platform::arch::flush_tlb();
}

static void finalize_thread_create(Thread* thread) {
   auto image_r = elf::Parser::parse(thread->image_ptr);
   assert(image_r, "Cannot parse the init ELF file, is it corrupted?");
   elf::Parser image = image_r.unwrap();

   // 4. Change aspace to the new thread
   change_aspace_to(thread);
   // 5. Activate the address space mappings
   thread->aspace.activate();
   // 6. Populate the ELF contents of the address space
   for (auto& ph : image.get_pheaders()) {
      if (ph.p_type != PT_LOAD) continue;
      const auto p_start = reinterpret_cast<uint8_t const*>(image.img) + ph.p_offset;
      const auto v_start = reinterpret_cast<void*>(ph.p_vaddr);
      cxx::memset(v_start, 0, ph.p_memsz);
      cxx::memcpy(v_start, p_start, ph.p_filesz);
   }
}

//===----------------------------------------------------------------------===//
// Public API
//===----------------------------------------------------------------------===//

void core::thread::init() {
   auto thread_pool_r = slab::alloc<Thread[MaxThreadsNum]>();
   assert(thread_pool_r, "Failed to allocate thread pool");
   thread_pool = reinterpret_cast<Thread*>(thread_pool_r.unwrap());

   for (int i = 0; i < MaxPriorityNum; ++i) {
      thread_freelist.push_back(thread_pool + i);
      thread_pool[i].state = Thread::State::INVALID;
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
   int64_t new_tid = thread - thread_pool;
   cxx::strncpy(thread->name, name, 64);
   thread->name[63] = '\0';
   thread->user_tid = new_tid;
   thread->user_pid = current_thread != nullptr ? current_thread->user_tid : -1;

   // 2c. Populate the new address space regions with the ELF sections
   uint64_t elf_end_addr = 0;
   for (auto& ph : image.get_pheaders()) {
      // Set the thread's TLS pointer
      if (ph.p_type == PT_TLS) thread->tls_address = ph.p_vaddr;
      // All the code below is for LOAD sections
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
                                 core::mem::Region::Flags{
                                       .readable = 1,
                                       .writable = 1,
                                       .executable = 0,
                                       .shared = 0,
                                       .lazy_commit = 1,
                                       .grows_down = 1,
                                 });
      if (!result) return destroy_and_return(result.status(), thread);
      result = aspace.add_region("heap", UserHeapRange.x, UserHeapRange.end - UserHeapRange.start,
                                 core::mem::Region::Flags{
                                       .readable = 1,
                                       .writable = 1,
                                       .executable = 0,
                                       .shared = 0,
                                       .lazy_commit = 1,
                                       .grows_down = 0,
                                 });
      if (!result) return destroy_and_return(result.status(), thread);
      result = aspace.add_region("initrd", UserInitrdAddress, core::mem::get_initrd_vmo(),
                                 core::mem::Region::Flags{
                                       .readable = 1,
                                       .writable = 0,
                                       .executable = 0,
                                       .shared = 1,
                                       .lazy_commit = 0,
                                       .grows_down = 0,
                                 });
      if (!result) return destroy_and_return(result.status(), thread);
      result = aspace.add_region("device", DeviceRange.start, DeviceRange.end - DeviceRange.start,
                                 core::mem::Region::Flags{
                                       .readable = 1,
                                       .writable = 1,
                                       .shared = 1,
                                       .lazy_commit = 1,
                                       .is_device = 1,
                                 });
      if (!result) return destroy_and_return(result.status(), thread);
   }

   // 2e. Stuff the task's register states
   thread->entry_address = image.img->e_entry;
   thread->saved_context.elr_elx = image.img->e_entry;
   thread->saved_context.sp_elx = UserStackRange.end;
   thread->image_ptr = image_ptr;

   // 3. Add the thread to the ready queue and wait for being sheduled
   thread_ready_queue[priority].push_back(thread);
   return new_tid;
}

void core::thread::exit(Thread* thread) {
   thread_ready_queue[thread->priority].remove(thread);
   thread->state = Thread::State::INVALID;
   thread_freelist.push_back(thread);
}

Thread* core::thread::schedule() {
   // FIXME(frank): Is current_thread involved for this scheduling?
   // Find the first thread from the highest-priority non-empty queue
   Thread* next_thread = nullptr;
   for (int i = 0; i < MaxPriorityNum; ++i) {
      // Skip empty queues
      if (thread_ready_queue[i].empty()) continue;
      next_thread = thread_ready_queue[i].pop_front();
      break;
   }

   if (!next_thread) {
      libkernel::log(LL::ERROR, "No more threads to run, halting...\r\n");
      platform::arch::halt();
   }

   libkernel::log(LL::VERBOSE, "Scheduling thread %s (TID: %lld, PID: %d, State: %s)\r\n",
                  next_thread->name, next_thread->user_tid, next_thread->user_pid,
                  thread_state_names[(int)next_thread->state]);

   return switch_to(next_thread);
}

Thread* core::thread::switch_to(Thread* other) {
   if (!other) [[unlikely]]
      panic("Attempting to switch to a null thread");

   Thread* old_thread = current_thread;
   current_thread = other;
   if (old_thread) thread_ready_queue[old_thread->priority].remove(old_thread);

   switch (current_thread->state) {
      case Thread::State::NEW:
         // If the other thread is NEW (just created), we need to populate the address space
         // with the ELF image to finalize the thread creation
         finalize_thread_create(current_thread);
         break;
      case Thread::State::READY:
         change_aspace_to(current_thread);
         break;
      default:
         libkernel::log(LL::ERROR,
                        "Attempting to schedule an invalid thread: %s (TID: %lld, State: %s)\r\n",
                        current_thread->name, current_thread->user_tid,
                        thread_state_names[(int)current_thread->state]);
         panic("Invalid thread state");
         break;
   }

   libkernel::log(LL::VERBOSE, "Switching to thread %s (TID: %lld, PID: %d, State: %s)\r\n",
                  current_thread->name, current_thread->user_tid, current_thread->user_pid,
                  thread_state_names[(int)current_thread->state]);
   current_thread->state = Thread::State::RUNNING;

   return old_thread;
}

void core::thread::add_back_to_ready_queue(Thread* thread) {
   assert(thread, "Attempting to add a null thread back to the ready queue");
   libkernel::log(LL::DEBUG, "Add %s (%lld) back to queue\r\n", thread->name, thread->user_tid);
   thread->state = Thread::State::READY;
   thread_ready_queue[thread->priority].push_back(thread);
}

void core::thread::remove_from_ready_queue(Thread* thread) {
   thread_ready_queue[thread->priority].remove(thread);
}

Result<Thread*> core::thread::get_thread_by_tid(int64_t tid) {
   if (tid < 0 || tid >= MaxThreadsNum) return E::INVALID;
   return &thread_pool[tid];
}
