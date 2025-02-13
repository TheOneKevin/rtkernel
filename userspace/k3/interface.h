#pragma once

#include <user/syscalls.h>

using user::syscalls::tid_t;

//===----------------------------------------------------------------------===//
// From init_main.cc
//===----------------------------------------------------------------------===//

tid_t get_nameserver();

//===----------------------------------------------------------------------===//
// From nameserver_main.cc
//===----------------------------------------------------------------------===//

struct TaskName {
   char name[32];
};

int register_as(TaskName name);
tid_t who_is(TaskName name);
