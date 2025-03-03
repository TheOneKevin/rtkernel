#pragma once

#include <user/syscalls.h>

#include "platform/platform.h"

struct TestParams {
   int msg_size;
   bool send_first;
   tid_t receiver_tid;
   int test_id;
};

constexpr int N = 512;

static inline uint64_t read_timer() {
   return (((uint64_t)platform::PeripheralMemoryMap.SysTimer.CHI.val()) << 32) |
          ((uint64_t)platform::PeripheralMemoryMap.SysTimer.CLO.val());
}

TestParams GetTestParams();
int NotifyTestDone(int test_id);
