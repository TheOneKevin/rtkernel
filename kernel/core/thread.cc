#include "core/thread.h"

#include <cxx/string.h>
#include <cxx/units.h>
#include <stdint.h>

#include "core/pmm.h"
#include "platform/exception.h"
#include "platform/arch.h"

using namespace core::thread;
using platform::exception::Frame;

Thread const* core::thread::current_thread = nullptr;
static Thread* current_thread_mut = nullptr;
cxx::IntrusivePQueue<Thread> thread_ready_pqueue;
static int64_t thread_id_counter = 0;

Thread::Thread(const char* name, uint64_t entry_address, int priority)
      : cxx::IntrusivePQueueNode<Thread>{priority},
        state{NEW},
        entry_address{entry_address},
        saved_context{} {
   // Copy over the name, and ensure it is null-terminated
   cxx::strncpy(this->name, name, 32);
   this->name[31] = '\0';
   // Set the ID only when the thread is added to the scheduler
   user_tid = -1;
   // Set the parent_id to the current thread's id
   user_pid = current_thread != nullptr ? current_thread->user_tid : -1;
}

void core::thread::init() {
   current_thread = nullptr;
   current_thread_mut = nullptr;
   thread_id_counter = 0;
   thread_ready_pqueue = cxx::IntrusivePQueue<Thread>{};
}

void core::thread::create(Thread& thread, bool add_to_queue) {
   using platform::exception::Frame;

   // Set the stack size to 1 page for now
   // FIXME(kevin): Allow stack growth? Guard pages?
   thread.stack_size = 1;
   // Allocate the stack and clear it
   auto stack_page_ptr = pmm::alloc_page();
   auto stack_limit = reinterpret_cast<uintptr_t>(stack_page_ptr);
   auto stack_top = stack_limit + 4_KiB - sizeof(Frame);
   // Now stuff the stack register states
   thread.saved_context.sp_elx = stack_top;
   thread.saved_context.elr_elx = thread.entry_address;

   // Allocate a new ID for the thread
   thread.user_tid = thread_id_counter++;

   // Now we're ready to add the thread to the scheduling queue
   if (add_to_queue) {
      thread_ready_pqueue.push(&thread);
   } else {
      switch_to(&thread);
   }
}

void core::thread::save_thread_state(Frame* frame) {
   cxx::memcpy(&current_thread_mut->saved_context, frame, sizeof(Frame));
}

void core::thread::restore_thread_state(Frame* where) {
   cxx::memcpy(where, &current_thread->saved_context, sizeof(Frame));
}

void core::thread::switch_to(Thread* other) {
   if (!other) { platform::arch::halt(); }

   current_thread = other;
   current_thread_mut = other;
   // FIXME(kevin): When MMU, do ASPACE switch here
}

platform::exception::Frame& core::thread::get_context() {
   return current_thread_mut->saved_context;
}

void core::thread::schedule() {
   // FIXME(kevin): Implement when we have preemption in userspace
}

void core::thread::yield() {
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
