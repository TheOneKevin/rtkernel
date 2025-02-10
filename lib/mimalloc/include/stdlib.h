#pragma once

#include <user/print.h>
#include <user/thread.h>

[[noreturn]] static inline void abort() {
   user::print("Aborting\r\n");
   user::thread::exit();
}
