#include "user/thread.h"

#include <cxx/string.h>
#include <tar/tar.h>

#include <stdexcept>

#include "core/constants.h"
#include "user/syscalls.h"

tid_t user::thread::create(int priority, const char* thread_name) {
   void const* image = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!cxx::strcmp(file.header->name, thread_name)) {
         image = file.header;
         break;
      }
   }
   if (!image) {
      throw std::invalid_argument{"Cannot find the thread image"};
   }
   auto tid = user::syscalls::Create(priority, reinterpret_cast<uint64_t>(image));
   if (tid < 0) {
      throw std::invalid_argument{"Create() syscall failed"};
   }
   return static_cast<tid_t>(tid);
}
