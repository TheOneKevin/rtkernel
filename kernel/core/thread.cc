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

static void hexdump(uint8_t* buf, int rows) {
   for (int row = 0; row < rows; row++) {
      libkernel::log(
            "%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X | "
            "%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c\r\n",
            (int)buf[0], (int)buf[1], (int)buf[2], (int)buf[3], (int)buf[4], (int)buf[5],
            (int)buf[6], (int)buf[7], (int)buf[8], (int)buf[9], (int)buf[10], (int)buf[11],
            (int)buf[12], (int)buf[13], (int)buf[14], (int)buf[15], buf[0] == 0 ? '.' : buf[0],
            buf[1] == 0 ? '.' : buf[1], buf[2] == 0 ? '.' : buf[2], buf[3] == 0 ? '.' : buf[3],
            buf[4] == 0 ? '.' : buf[4], buf[5] == 0 ? '.' : buf[5], buf[6] == 0 ? '.' : buf[6],
            buf[7] == 0 ? '.' : buf[7], buf[8] == 0 ? '.' : buf[8], buf[9] == 0 ? '.' : buf[9],
            buf[10] == 0 ? '.' : buf[10], buf[11] == 0 ? '.' : buf[11],
            buf[12] == 0 ? '.' : buf[12], buf[13] == 0 ? '.' : buf[13],
            buf[14] == 0 ? '.' : buf[14], buf[15] == 0 ? '.' : buf[15]);
      buf += 16;
   }
}

static inline Result<int64_t> destroy_and_return(E err, Thread* thread) {
   // FIXME(frank): Do we need anything other than putting the thread back to freelist?
   thread_freelist.push_back(thread);
   return err;
}

static inline void pop_current_thread() {
   auto& curr_priority_queue = thread_ready_queue[current_thread_mut->priority];
   assert(current_thread_mut == curr_priority_queue.first(),
          "Current thread is not the first in the queue of its priority");
   curr_priority_queue.pop_front();
}

static inline void change_aspace_to(Thread* thread) {
   platform::arch::write_ttbr0_el1(thread->aspace.l0_address());
   platform::arch::flush_tlb();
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
   }

   assert(next_thread->state != Thread::State::INVALID, "Try to schedule an invalid thread");
   assert(next_thread->state != Thread::State::WAITING, "Try to schedule a waiting thread");
   assert(next_thread->state != Thread::State::RUNNING, "Try to schedule a running thread");

   switch (next_thread->state) {
      case Thread::State::NEW: {
         // If the next thread is NEW (just created), we need to continue the steps from
         // `thread::create` and populate the address space with the ELF image.
         auto image_r = elf::Parser::parse(next_thread->image_ptr);
         assert(image_r, "Cannot parse the init ELF file, is it corrupted?");
         elf::Parser image = image_r.unwrap();

         current_thread_mut = next_thread;
         change_aspace_to(current_thread_mut);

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
         break;
      }
      case Thread::State::READY: {
         current_thread_mut = next_thread;
         change_aspace_to(current_thread_mut);
         break;
      }
      default:
         break;
   }

   // Mark it as running
   current_thread_mut->state = Thread::State::RUNNING;
   libkernel::log("Switching to thread %s (TID: %d, PID: %d)\r\n", current_thread_mut->name,
                  current_thread_mut->user_tid, current_thread_mut->user_pid);
}

void core::thread::send(int tid, const char* msg, int msglen, char* reply, int replylen) {
   libkernel::log("[Thread %lld] Tid = %lld, Msglen = %d, Replylen = %d\r\n",
                  current_thread_mut->user_tid, (int64_t)tid, msglen, replylen);

   // 1. Grab the thread and check if it exists
   if (tid < 0 || tid >= MaxThreadsNum) {
      current_thread_mut->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   Thread* recv = thread_pool_head + tid;
   if (recv->state == Thread::State::INVALID) {
      current_thread_mut->set_retcode(static_cast<uint64_t>(-1));
      return;
   }

   // 2. Bounds sanity check
   if (msglen < 0 || msglen > MaxMessageLength || replylen < 0 || replylen > MaxMessageLength) {
      current_thread_mut->set_retcode(static_cast<uint64_t>(-2));
      return;
   }

   // 3. Copy the message into the current task's IPC buffer
   cxx::memcpy(current_thread_mut->ipc.buf, msg, msglen);
   current_thread_mut->ipc.send.msg_len = msglen;
   current_thread_mut->ipc.send.expected_reply_len = replylen;
   current_thread_mut->ipc.send.user_reply_buf = reply;
   current_thread_mut->ipc.send.receiver = recv;
   hexdump(current_thread_mut->ipc.buf, cxx::align_up(msglen, 16) / 16);

   // 4. Check the receiver thread to see if it's waiting on us
   // a) If it is, then stuff the return code from the Receive syscall.
   //    Put the receiver back to the ready queue and dump the message into the userspace buffer.
   //    Then wait for the receiver to reply.
   // b) Otherwise, put the sender in receiver's mailbox and wait.
   if (recv->state == Thread::State::WAITING) {
      current_thread_mut->state = Thread::State::WAITING;
      current_thread_mut->ipc.state = Ipc::State::AWAIT_REPLY;
      assert(recv->ipc.state == Ipc::State::AWAIT_SEND);
      pop_current_thread();

      int actual_size = cxx::min(msglen, recv->ipc.receive.expected_send_len);
      recv->state = Thread::State::READY;
      recv->set_retcode(actual_size);
      thread_ready_queue[recv->priority].push_back(recv);
      change_aspace_to(recv);
      cxx::memcpy(recv->ipc.receive.user_send_buf, current_thread_mut->ipc.buf, actual_size);
      *(recv->ipc.receive.user_tid_buf) = current_thread_mut->user_tid;

   } else {
      current_thread_mut->state = Thread::State::WAITING;
      current_thread_mut->ipc.state = Ipc::State::AWAIT_RECEIVE;
      pop_current_thread();

      auto node_buf = slab::alloc<NodeTid>();
      assert(node_buf, "Failed to allocate NodeTid");
      recv->mailbox.push_back(new (node_buf.unwrap()) NodeTid{current_thread_mut->user_tid});
   }
}

void core::thread::receive(int* tid, char* msg, int msglen) {
   libkernel::log("[Thread %lld] Msglen = %d, IsWaiting = %s\r\n", current_thread_mut->user_tid,
                  msglen, current_thread_mut->mailbox.empty() ? "Yes" : "No");

   // 1. If there's no sender in the mailbox, put this thread into WAITING
   if (current_thread_mut->mailbox.empty()) {
      current_thread_mut->state = Thread::State::WAITING;
      current_thread_mut->ipc.state = Ipc::State::AWAIT_SEND;
      current_thread_mut->ipc.receive.user_tid_buf = tid;
      current_thread_mut->ipc.receive.user_send_buf = msg;
      current_thread_mut->ipc.receive.expected_send_len = msglen;
      pop_current_thread();
      return;
   }

   // 2. Otherwise, pop 1 thread from the mailbox and copy the message
   int64_t sender_tid = current_thread_mut->mailbox.pop_front()->tid;
   // FIXME(frank): free the NodeTid?
   Thread* sender = thread_pool_head + sender_tid;
   assert(sender->state == Thread::State::WAITING);
   assert(sender->ipc.state == Ipc::State::AWAIT_RECEIVE);

   int actual_size = cxx::min(msglen, sender->ipc.send.msg_len);
   cxx::memcpy(msg, sender->ipc.buf, actual_size);
   *tid = sender->user_tid;
   current_thread_mut->set_retcode(actual_size);
   sender->ipc.state = Ipc::State::AWAIT_REPLY;
}

void core::thread::reply(int tid, void* reply, int replylen) {
   libkernel::log("[Thread %lld] Tid = %lld, Replylen = %d\r\n", current_thread_mut->user_tid,
                  (int64_t)tid, replylen);

   // 1. Grab the TID and see if there's a reply at all
   if (tid < 0 || tid >= MaxThreadsNum) {
      current_thread_mut->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   Thread* sender = thread_pool_head + tid;
   if (sender->state == Thread::State::INVALID) {
      current_thread_mut->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   if (sender->ipc.state != Ipc::State::AWAIT_REPLY ||
       sender->ipc.send.receiver != current_thread_mut) {
      current_thread_mut->set_retcode(static_cast<uint64_t>(-2));
      return;
   }
   assert(sender->state == Thread::State::WAITING);

   // 2. Stuff the reply into the sender thread
   int actual_size = cxx::min(replylen, sender->ipc.send.expected_reply_len);
   cxx::memcpy(sender->ipc.buf, reply, actual_size);
   hexdump((uint8_t*)reply, cxx::align_up(actual_size, 16) / 16);
   change_aspace_to(sender);
   cxx::memcpy(sender->ipc.send.user_reply_buf, sender->ipc.buf, actual_size);

   // 3. Put the sender back to ready queue and set the return code
   sender->state = Thread::State::READY;
   sender->ipc.state = Ipc::State::INITIAL;
   sender->set_retcode(actual_size);
   thread_ready_queue[sender->priority].push_back(sender);
}
