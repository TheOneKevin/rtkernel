#include "core/thread.h"

namespace core::thread {

cxx::IntrusivePQueue<Thread> thread_pqueue;

Thread::Thread(const char* name, int thread_id, void* stack_ptr,
               size_t stack_size, EntryFunction entry, int priority)
   : cxx::IntrusivePQueueNode<Thread>(priority), thread_id(thread_id),
     stack_ptr(stack_ptr), stack_size(stack_size), entry(entry)
{
   libkernel::strcpy(this->name, name);
}

} // namespace core::thread
