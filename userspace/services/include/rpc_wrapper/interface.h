#pragma once

#include <user/rpc.h>

#include "rpc_wrapper/tty.h"

//===----------------------------------------------------------------------===//
// Extra public data structures
//===----------------------------------------------------------------------===//

struct TaskName {
   static constexpr size_t MaxNameLength = 31;

   char name[MaxNameLength + 1];
};

constexpr int ServerPriority = 3;
constexpr int NotifierPriority = 1;
constexpr int IdlePriority = 31;

void InitdSystemStart();

//===----------------------------------------------------------------------===//
// Service RPC definition
//===----------------------------------------------------------------------===//

namespace rpc_wrapper::io {

   char Read(int timeout);
   void Write(TxPacket);

} // namespace rpc_wrapper::io

namespace rpc_wrapper::ns {

   int RegisterAs(TaskName);
   tid_t WhoIs(TaskName);
   tid_t TryGetName(TaskName);

} // namespace rpc_wrapper::ns

namespace rpc_wrapper::clock {

   int Time();
   int Delay(int ticks);
   int DelayUntil(int ticks);
   int UpdateTime(int new_time);

} // namespace rpc_wrapper::clock
