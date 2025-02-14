#pragma once

#include <user/syscalls.h>

using user::syscalls::tid_t;

struct ClientParams {
   tid_t ns_tid;
   int t;
   int n;
};

//===----------------------------------------------------------------------===//
// From init_main.cc
//===----------------------------------------------------------------------===//

ClientParams get_parameters();

//===----------------------------------------------------------------------===//
// From nameserver_main.cc
//===----------------------------------------------------------------------===//

struct TaskName {
   char name[32];
};

int register_as(TaskName name);
tid_t who_is(TaskName name);
