#pragma once

#include <stdint.h>
#include <user/rpc.h>

#include "rpc_wrapper/tty.h"
#include "user/syscalls.h"

//===----------------------------------------------------------------------===//
// Extra public data structures
//===----------------------------------------------------------------------===//

struct TaskName {
   static constexpr size_t MaxNameLength = 31;
   char name[MaxNameLength + 1];
};

constexpr int ServerPriority = 1;
constexpr int NotifierPriority = 2;
constexpr int IdlePriority = 31;

void InitdSystemStart();

//===----------------------------------------------------------------------===//
// Service RPC definition
//===----------------------------------------------------------------------===//

namespace rpc_wrapper::io {

   RxPacket Read(int channel, int timeout);
   void Write(TxPacket);

} // namespace rpc_wrapper::io

namespace rpc_wrapper::ns {
   struct Task {
      tid_t id = tid_t::INVALID;
      int channel = -1;
      constexpr bool valid() const { return id != tid_t::INVALID && channel >= 0; }
   };

   int RegisterAs(TaskName, int channel);
   Task WhoIs(TaskName);
   Task TryGetName(TaskName);

} // namespace rpc_wrapper::ns

namespace rpc_wrapper::pts {

   ns::Task Open();
   TaskName Name(int channel);
   void Close(int N);

} // namespace rpc_wrapper::pts

namespace rpc_wrapper::clock {

   int Time();
   int Delay(int ticks);
   int DelayUntil(int ticks);
   int UpdateTime(int new_time);

} // namespace rpc_wrapper::clock

namespace rpc_wrapper::marklin {

   void Init();
   void LocateTrain(uint8_t train);
   void SetTrainSpeed(uint8_t train, uint8_t speed);
   // void ReverseTrain(uint8_t train);
   void SetSwitch(uint8_t sw, char direction);
   void StopAtSensor(uint8_t train, uint8_t bank, uint8_t idx, int offset);
   void StopAll();

} // namespace rpc_wrapper::marklin
