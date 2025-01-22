#include "core/thread.h"

using namespace core::thread;

cxx::IntrusivePQueue<Thread> core::thread::thread_pqueue;

Thread::Thread(const char* name, int thread_id, void* stack_ptr,
               size_t stack_size, EntryFunction entry, int priority)
   : cxx::IntrusivePQueueNode<Thread>(priority), thread_id(thread_id),
     stack_ptr(stack_ptr), stack_size(stack_size), entry(entry)
{
   cxx::strcpy(this->name, name);
}
