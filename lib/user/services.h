#pragma once

#include <string_view>

#include "user/rpc.h"

namespace user::services {

   rpc::client& nameserver();
   void register_as(std::string_view name);
   rpc::client& who_is(const char* name);
   bool name_exists(const char* name);
   int putc(FILE*, char c);
   int getc(FILE*, int timeout = -1);
   int fflush(FILE*);

} // namespace user::services