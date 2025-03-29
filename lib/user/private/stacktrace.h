#pragma once

#include <cxx/utility.h>

#include <cstdint>

namespace user::internal {

   struct stackframe {
      uint64_t fp;
      uint64_t sp;
      uint64_t pc;
   };

   using FnStackWalkerT = bool (*)(stackframe *, void *);

   NOINLINE void walk_stackframe(FnStackWalkerT fn, void *data);

} // namespace user::internal
