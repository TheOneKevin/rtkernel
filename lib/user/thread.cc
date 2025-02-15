#include "user/thread.h"

#include <cxx/string.h>
#include <tar/tar.h>

#include "core/constants.h"
#include "user/print.h"
#include "user/syscalls.h"

int user::thread::create(int priority, const char* thread_name) {
   void* image = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!cxx::strcmp(file.header->name, thread_name)) {
         image = file.file;
         break;
      }
   }
   if (!image) return -3;
   return user::syscalls::Create(priority, reinterpret_cast<uint64_t>(image));
}
