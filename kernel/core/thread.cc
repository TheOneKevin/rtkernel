#include <stdint.h>
#include "core/thread.h"

using namespace core::thread;

Thread* core::thread::current_thread = nullptr;
cxx::IntrusivePQueue<Thread> core::thread::thread_ready_pqueue;

Thread::Thread(const char *name, int thread_id, void *stack_ptr,
               size_t stack_size, EntryFunction entry, int priority)
   : cxx::IntrusivePQueueNode<Thread>(priority),
     thread_id(thread_id), stack_ptr(stack_ptr), stack_size(stack_size),
     state(NEW), context_ptr(nullptr), entry(entry)
{
   cxx::strcpy(this->name, name);
}

void core::thread::create(int priority, void (*function)()) {
   // TODO: Implement thread creation
   (void)priority;
   (void)function;
}

void core::thread::my_tid() {
   // Write the thread_id to x0 in the ExceptionFrame since it will be
   // finally restored when get back to the user space.
   current_thread->context_ptr->x[0] = current_thread->thread_id;
}

void core::thread::my_parent_tid() {
   // Write the parent thread_id to x0 in the ExceptionFrame since it will
   // be finally restored when get back to the user space.
   current_thread->context_ptr->x[0] = current_thread->parent_id;
}

void core::thread::yield() {
   // When a thread yields, its priority will become the lowest, and
   // push back to the ready queue.
   current_thread->state = CONTINUE;
   current_thread->change_proirity(INT32_MAX);
   thread_ready_pqueue.push(current_thread);
   current_thread = thread_ready_pqueue.pop();
}

void core::thread::exit() {
   // TODO: free current_thread
   current_thread = thread_ready_pqueue.pop();
}
