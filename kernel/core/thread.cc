#include "core/thread.h"

#include <cxx/linked_list.h>
#include <cxx/new.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <elf/elf.h>
#include <libkernel/assert.h>
#include <libkernel/status.h>

#include "core/constants.h"
#include "core/loader.h"
#include "core/slab.h"
#include "core/vm.h"
#include "platform/arch.h"
#include "platform/exception.h"
#include "platform/mmu.h"

using namespace core::thread;
using loader::Range;

namespace core::thread {
   Thread* __current_thread = nullptr;
} // namespace core::thread

static Thread* thread_pool = nullptr;
static cxx::IntrusiveList<Thread> thread_freelist;
static cxx::IntrusiveList<Thread> thread_ready_queue[MaxPriorityNum];

Thread::Thread(mem::Page* l0, uint64_t priority, elf::Parser& parser)
      : cxx::IntrusiveListNode<Thread>{},
        user_tid{-1},
        user_pid{-1},
        priority{priority},
        state{State::CREATING},
        entry_address{0},
        saved_context{},
        aspace{l0},
        image{parser} {}

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static const char* thread_state_names[] = {"INVALID", "NEW", "READY", "RUNNING", "WAITING"};

static inline Result<int64_t> destroy_and_return(E err, Thread* thread) {
   // FIXME(frank): Do we need anything other than putting the thread back to freelist?
   thread_freelist.push_back(thread);
   return err;
}

static void finalize_thread_create(Thread* thread) {
   // 1. Activate the address space mappings, note that we're already in this
   // thread's address space when this is called!
   thread->aspace.activate();
   // 3. Populate the ELF contents of the address space
   auto img = reinterpret_cast<uint8_t const*>(thread->image.img);
   for (auto& ph : thread->image.get_pheaders()) {
      if (ph.p_type != PT_LOAD) continue;
      const auto p_start = img + ph.p_offset;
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
   if (!image_r) return image_r.status();
   elf::Parser image = image_r.unwrap();

   // 2. Allocate the thread struct, and grab the address space struct out of it
   Thread* thread;
   {
      // 2a. Allocate the L0 page table
      mem::PageList l0list{};
      auto res = slab::alloc(4_KiB, 4_KiB);
      if (!res) return res.status();

      // 2b. Grab the physical address from virtual
      auto l0 = reinterpret_cast<platform::mmu::TableDescriptor*>(res.unwrap());
      auto pfn = core::mem::traverse(reinterpret_cast<uint64_t>(l0)).phys_addr;
      auto l0table_page = core::mem::phys_to_pfn(pfn * 4_KiB);

      // 2c. Clear the table and set up the recursive mapping
      cxx::memset(l0, 0, 4_KiB);
      l0[511] = platform::mmu::UnifyDescriptors(
            platform::mmu::TableDescriptor{.valid = 1, .table_phys_addr = pfn});

      // 2d. Grab a free thread from the thread slab array
      thread = thread_freelist.pop_front();
      if (!thread) return E::OUT_OF_MEMORY;
      new ((void*)thread) Thread(l0table_page, priority, image);
   }
   auto& aspace = thread->aspace;

   // 3. Populate the new thread structure
   int64_t new_tid = thread - thread_pool;
   cxx::strncpy(thread->name, name, 64);
   thread->name[63] = '\0';
   thread->user_tid = new_tid;
   thread->user_pid = cur_thread() != nullptr ? cur_thread()->user_tid : -1;

   // 4. Populate the new address space regions with the ELF sections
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

   // 5. Add the following sections to the task address space, allocating as needed
   //  - Stack, grows down, r/w
   //  - Heap, grows up, r/w
   //  - Device, shared memory, r/w
   //  - Initrd, shared memory, r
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

   // 6. Stuff the task's register states
   thread->entry_address = image.img->e_entry;
   thread->saved_context.elr_elx = image.img->e_entry;
   thread->saved_context.sp_elx = UserStackRange.end;
   thread->image = image;

   // 7. Add the thread to the ready queue and wait for being sheduled
   thread->add_to_scheduler();
   thread->state = Thread::State::CREATING;

   // 8. The remaining creation steps will be in finalize_thread_create()
   return new_tid;
}

void core::thread::Thread::destory() {
   remove_from_scheduler();
   state = Thread::State::INVALID;
   thread_freelist.push_back(this);
   if (cur_thread() == this) [[likely]]
      __current_thread = nullptr;
}

size_t core::thread::Thread::receive_one_mailbox() {
   auto tid = ipc.receive.user_tid_buf;
   auto msglen = ipc.receive.expected_send_len;
   auto msg = ipc.receive.user_send_buf;
   assert(!mailbox.empty());
   auto sender = mailbox.pop_back();
   const auto actual_size = cxx::min(msglen, sender->ipc.send.msg_len);
   assert(sender->state == Thread::State::IPC_WAIT);
   assert(sender->ipc.state == Ipc::State::AWAIT_RECEIVE);
   cxx::memcpy(msg, sender->ipc.buf, actual_size);
   *tid = sender->user_tid;
   sender->ipc.state = Ipc::State::AWAIT_REPLY;
   return actual_size;
}

void core::thread::schedule() {
   // 1. Run the scheduling algorithm to determine the next thread
   Thread* next_thread = nullptr;
   for (int i = 0; i < MaxPriorityNum; ++i) {
      if (!thread_ready_queue[i].empty()) {
         next_thread = thread_ready_queue[i].pop_front();
         break;
      }
   }

   // 2. Make sure the thread to be scheduled exists and is valid
   if (!next_thread && !cur_thread()) {
      libkernel::log(LL::ERROR, "No more threads to run, halting...\r\n");
      platform::arch::halt();
   } else if (!next_thread && cur_thread()) {
      assert(cur_thread()->state == Thread::State::RUNNING);
      next_thread = cur_thread();
      if (next_thread->state == Thread::State::RUNNING) {
         next_thread->state = Thread::State::READY;
      }
   }
   assert(next_thread->state != Thread::State::INVALID, "Attempt to schedule invalid thread");
   if (cur_thread()) {
      libkernel::log(LL::VERBOSE, "Was thread %s (TID: %lld)\r\n", cur_thread()->name,
                     cur_thread()->user_tid);
   }
   libkernel::log(LL::VERBOSE, "Scheduling thread %s (TID: %lld, PID: %d, State: %s)\r\n",
                  next_thread->name, next_thread->user_tid, next_thread->user_pid,
                  thread_state_names[(int)next_thread->state]);

   // 3. Change to this thread's address space
   Thread* old = nullptr;
   if (next_thread != cur_thread()) [[likely]] {
      old = switch_to(next_thread);
   }

   // 4. Take action depending on the thread's state
   switch (cur_thread()->state) {
      case Thread::State::CREATING:
         finalize_thread_create(cur_thread());
         cur_thread()->state = Thread::State::READY;
         break;
      case Thread::State::READY:
         break;
      case Thread::State::IPC_DEFERRED:
         // 1. Has the receiver replied to us?
         // 2. Has the sender sent us something?
         if (cur_thread()->ipc.state == Ipc::State::REPLIED) {
            libkernel::log(LL::DEBUG, "Thread [%lld] state is REPLIED\r\n", cur_thread()->user_tid);
            auto sender = cur_thread();
            cxx::memcpy(sender->ipc.send.user_reply_buf, sender->ipc.buf, sender->ipc.send.msg_len);
            sender->state = Thread::State::IPC_WAIT;
            sender->ipc.state = Ipc::State::AWAIT_REPLY;
         } else if (cur_thread()->ipc.state == Ipc::State::SENT) {
            libkernel::log(LL::DEBUG, "Thread [%lld] state is SENT\r\n", cur_thread()->user_tid);
            const auto rc = cur_thread()->receive_one_mailbox();
            cur_thread()->set_retcode(rc);
         }
         break;
      default:
         libkernel::log(LL::ERROR, "Thread state is invalid: %s (TID: %lld, State: %s)\r\n",
                        cur_thread()->name, cur_thread()->user_tid,
                        thread_state_names[(int)cur_thread()->state]);
         panic("Invalid thread state");
         break;
   }
   cur_thread()->state = Thread::State::RUNNING;
   if (old) {
      old->add_to_scheduler();
   }
}

Thread* core::thread::switch_to(Thread* other) {
   if (!other) [[unlikely]] {
      panic("Attempting to switch to a null thread");
   }
   Thread* old_thread = cur_thread();
   __current_thread = other;
   libkernel::log(LL::VERBOSE, "Switching to thread %s (TID: %lld, PID: %d, State: %s)\r\n",
                  cur_thread()->name, cur_thread()->user_tid, cur_thread()->user_pid,
                  thread_state_names[(int)cur_thread()->state]);
   platform::arch::write_ttbr0_el1(other->aspace.l0_address());
   platform::arch::write_tpidr_el0(other->tls_address);
   platform::arch::flush_tlb();
   return old_thread;
}

void core::thread::Thread::add_to_scheduler() {
   libkernel::log(LL::DEBUG, "Add %s (%lld) back to queue\r\n", name, user_tid);
   if(state == Thread::State::RUNNING) {
      state = Thread::State::READY;
   }
   thread_ready_queue[priority].push_back(this);
}

void core::thread::Thread::remove_from_scheduler() {
   libkernel::log(LL::DEBUG, "Remove %s (%lld) from the queue\r\n", name, user_tid);
   thread_ready_queue[priority].remove(this);
   if (this == cur_thread()) {
      __current_thread = nullptr;
   }
}

Result<Thread*> core::thread::get_thread_by_tid(int64_t tid) {
   if (tid < 0 || tid >= MaxThreadsNum) return E::INVALID;
   auto res = &thread_pool[tid];
   if (res->state == Thread::State::INVALID) return E::INVALID;
   return res;
}
