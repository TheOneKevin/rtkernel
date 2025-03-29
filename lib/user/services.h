#pragma once

#include <sys/types.h>
#include <string_view>

#include "user/rpc.h"

namespace rpc_wrapper::ns {
   struct Task;
}

namespace user::services {

   using task_desc = std::pair<int, tid_t>;

   void register_as(std::string_view name, int channel = 0);
   rpc::client& who_is(const char* name);
   int putc(FILE*, char c);
   int getc(FILE*, us_t timeout = 0_us);

   tick_t time();
   void delay(tick_t ticks);
   void delay_until(tick_t ticks);

   rpc::client& nameserver();
   task_desc who_is_channel(const char* name);
   bool name_exists(const char* name);

   int fflush(FILE*);
   int open(const char* pathname, int flags = 0, mode_t mode = 0);
   FILE* fdopen(int fd, const char* mode);
   int posix_openpt(int);
   std::string ptsname(int fd);
   int reopen(rpc_wrapper::ns::Task&);

} // namespace user::services