#pragma once

#include <cxx/units.h>
#include <user/syscalls.h>
#include <core/constants.h>

using user::syscalls::tid_t;
constexpr int64_t TickLength = (int64_t)core::KernelTickInterval;

struct ClientParams {
   int i;
   tid_t nameserver_tid;
   int delay_ticks;
   int delay_times;
};

//===----------------------------------------------------------------------===//
// From init_main.cc
//===----------------------------------------------------------------------===//

ClientParams GetParameters();

//===----------------------------------------------------------------------===//
// From nameserver_main.cc
//===----------------------------------------------------------------------===//

struct TaskName {
   char name[32];
};

int RegisterAs(TaskName name);
tid_t WhoIs(TaskName name);

//===----------------------------------------------------------------------===//
// From clockserver_main.cc
//===----------------------------------------------------------------------===//

int Time(tid_t tid);
int Delay(tid_t tid, int ticks);
int DelayUntil(tid_t tid, int ticks);
int UpdateTime(int new_time);
