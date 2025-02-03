#include "core/thread.h"

#include <cxx/new.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <stdint.h>

#include "core/slab.h"
#include "platform/arch.h"
#include "platform/exception.h"

using namespace core::thread;
using platform::exception::Frame;

Thread const* core::thread::current_thread = nullptr;
Thread* core::thread::current_thread_mut = nullptr;
cxx::IntrusivePQueue<Thread> thread_ready_pqueue;
static int64_t thread_id_counter = 0;

void core::thread::init() {
   current_thread = nullptr;
   current_thread_mut = nullptr;
   thread_id_counter = 0;
   thread_ready_pqueue = cxx::IntrusivePQueue<Thread>{};
}

Result<Thread*> core::thread::create(const char* name, uint64_t entry_address, int priority) {
   Thread* thread;
   {
      auto buf = core::slab::alloc<Thread>();
      if (!buf) return buf.status();
      thread = new (buf.unwrap()) Thread(priority);
   }
   // Copy over the name, and ensure it is null-terminated
   cxx::strncpy(thread->name, name, Thread::MAX_NAME_LEN);
   // Set the parent_id to the current thread's id
   thread->user_pid = current_thread != nullptr ? current_thread->user_tid : -1;
   // Set the stack size to 1 page for now
   // FIXME(kevin): Allow stack growth? Guard pages?
   thread->stack_size = 1;
   // Allocate the stack and clear it
   auto stack_page_ptr = core::slab::alloc(4_KiB, 8);
   assert(stack_page_ptr);
   auto stack_limit = reinterpret_cast<uint64_t>(stack_page_ptr.unwrap());
   auto stack_top = stack_limit + 4_KiB - sizeof(Frame);
   // Now stuff the stack register states
   thread->entry_address = entry_address;
   thread->saved_context.sp_elx = stack_top;
   thread->saved_context.elr_elx = thread->entry_address;
   // Allocate a new ID for the thread
   thread->user_tid = thread_id_counter++;
   return thread;
}

void core::thread::switch_to(Thread* other) {
   if (!other) {
      platform::arch::halt();
   }

   current_thread = other;
   current_thread_mut = other;
   // FIXME(kevin): When MMU, do ASPACE switch here
}

void core::thread::schedule() {
   // When a thread yields, its priority will become the lowest, and
   // push back to the ready queue.
   current_thread_mut->state = Thread::State::CONTINUE;
   current_thread_mut->change_priority(INT32_MAX);
   thread_ready_pqueue.push(current_thread_mut);
   switch_to(thread_ready_pqueue.pop());
}

void core::thread::exit() {
   // FIXME(frank): Destroy the current_thread
   switch_to(thread_ready_pqueue.pop());
}
