#include "core/thread.h"

#include <cxx/units.h>
#include <cxx/string.h>
#include <stdint.h>

#include "platform/exception.h"

using namespace core::thread;

Thread const* core::thread::current_thread = nullptr;
static Thread* current_thread_mut = nullptr;
cxx::IntrusivePQueue<Thread> thread_ready_pqueue;
int64_t thread_id_counter = 0;

Thread::Thread(const char* name, uint64_t entry_address, int priority)
      : cxx::IntrusivePQueueNode<Thread>{priority},
        state{NEW},
        entry_address{entry_address},
        context{} {
   // Copy over the name, and ensure it is null-terminated
   cxx::memcpy(this->name, name, 32);
   this->name[31] = '\0';
   // Set the ID only when the thread is added to the scheduler
   user_tid = -1;
   // Set the parent_id to the current thread's id
   user_pid = current_thread ? current_thread->user_tid : -1;
}

void core::thread::create(Thread& thread) {
   thread.stack_size = 1;
   
   // FIXME(kevin): Allocate stack space
   // FIXME(kevin): Get rid of the thread.context structure

   cxx::memset(&thread.context.x, 0, sizeof(platform::exception::Frame::x));
   thread.user_tid = thread_id_counter++;
   thread.context.elr_elx = thread.entry_address;
   thread.context.lr = 0;
   thread.context.sp_elx = 0;
   thread.context.spsr_elx = 0;
}

void core::thread::schedule() {}

void core::thread::yield() {
   // When a thread yields, its priority will become the lowest, and
   // push back to the ready queue.
   current_thread_mut->state = Thread::State::CONTINUE;
   current_thread_mut->change_priority(INT32_MAX);
   thread_ready_pqueue.push(current_thread_mut);
   current_thread_mut = thread_ready_pqueue.pop();
   current_thread = current_thread_mut;
}

void core::thread::exit() {
   // FIXME: free current_thread
   current_thread_mut = thread_ready_pqueue.pop();
   current_thread = current_thread_mut;
}
