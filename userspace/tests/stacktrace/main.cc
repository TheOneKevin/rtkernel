#include <user/private/stacktrace.h>
#include <stdexcept>
#include "user/print.h"
#include "user/thread.h"

static bool walk(user::internal::stackframe* fr, void*) {
   user::log("pc=%08llx\r\n", fr->pc);
   return false;
}

NOINLINE void C() {
   user::internal::walk_stackframe(walk, nullptr);
   user::thread::print_stack_trace();
}

NOINLINE void B() {
   C();
   throw std::runtime_error{"testing stacktrace upon exit..."};
}

NOINLINE void A() {
   B();
}

NOINLINE void main() {
   A();
}
