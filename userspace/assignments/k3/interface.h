#pragma once

#include <user/syscalls.h>

//===----------------------------------------------------------------------===//
// From init_main.cc
//===----------------------------------------------------------------------===//

struct ClientParams {
   int idx;
   tid_t nameserver_tid;
   int delay_ticks;
   int delay_times;
};

ClientParams GetParameters();
