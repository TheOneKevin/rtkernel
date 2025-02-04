#include "core/thread.h"

#include <cxx/new.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <libkernel/stdio.h>
#include <stdint.h>

#include "core/slab.h"
#include "cxx/linked_list.h"
#include "platform/arch.h"
#include "platform/exception.h"

using namespace core::thread;
using platform::exception::Frame;

namespace core::thread {
   Thread* current_thread_mut = nullptr;
   cxx::IntrusiveList<Thread> thread_ready_queue;
   Thread* thread_slab_cache;
} // namespace core::thread

static cxx::IntrusiveList<Thread> thread_freelist;

static inline auto get_tid(Thread* thread) { return thread - thread_slab_cache; }

void core::thread::init() {
   current_thread_mut = nullptr;
   thread_ready_queue = cxx::IntrusiveList<Thread>{};
   thread_freelist = cxx::IntrusiveList<Thread>{};
   auto thread_arr = slab::alloc<Thread[MaxNumThreads]>();
   assert(thread_arr);
   thread_slab_cache = reinterpret_cast<Thread*>(thread_arr.unwrap());
   for (int i = MaxNumThreads - 1; i >= 0; i--) {
      auto thread = new (&thread_slab_cache[i]) Thread(0);
      thread_freelist.push_back(thread);
   }
}

Result<Thread*> core::thread::create(const char* name, uint64_t entry_address, int) {
   if (thread_freelist.empty()) return E::INVALID;
   // Allocate the stack and clear it
   auto stack_page_ptr = core::slab::alloc(4_KiB, 8);
   if (!stack_page_ptr) return E::INVALID;
   auto stack_limit = reinterpret_cast<uint64_t>(stack_page_ptr.unwrap());
   auto stack_top = stack_limit + 4_KiB - sizeof(Frame);
   auto thread = thread_freelist.pop_back();
   thread->user_tid = get_tid(thread);
   cxx::strncpy(thread->name, name, Thread::MAX_NAME_LEN);
   thread->user_pid = current_thread() != nullptr ? current_thread()->user_tid : -1;
   thread->stack_size = 1;
   thread->entry_address = entry_address;
   thread->saved_context.sp_elx = stack_top;
   thread->saved_context.elr_elx = thread->entry_address;
   thread->state = Thread::State::NEW;
   return thread;
}

Thread* core::thread::switch_to(Thread* other) {
   if (!other) {
      libkernel::log("No more running threads! Halting...\r\n");
      platform::arch::halt();
   }
   assert(other->state != Thread::State::INVALID);
   auto tmp = current_thread_mut;
   current_thread_mut = other;
   thread_ready_queue.remove(other);
   // FIXME(kevin): When MMU, do ASPACE switch here
   return tmp;
}

void core::thread::schedule(bool remove) {
   // When a thread yields, its priority will become the lowest, and
   // push back to the ready queue.
   assert(current_thread_mut->state != Thread::State::INVALID);
   if(current_thread_mut->state == Thread::State::NEW)
      current_thread_mut->state = Thread::State::RUNNING;
   auto thread = switch_to(thread_ready_queue.pop_front());
   if (!remove) thread_ready_queue.push_back(thread);
}

void core::thread::exit() {
   // FIXME(frank): Destroy the current_thread
   auto thread = switch_to(thread_ready_queue.pop_back());
   thread->state = Thread::State::INVALID;
   thread_freelist.push_back(thread);
}
