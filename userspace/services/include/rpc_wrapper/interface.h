#pragma once

#include <user/rpc.h>

#include "rpc_wrapper/marklin.h"
#include "rpc_wrapper/tty.h"
#include "user/syscalls.h"

//===----------------------------------------------------------------------===//
// Extra public data structures
//===----------------------------------------------------------------------===//

struct TaskName {
   static constexpr size_t MaxNameLength = 31;
   char name[MaxNameLength + 1];
};

//===----------------------------------------------------------------------===//
// Service RPC definition
//===----------------------------------------------------------------------===//

namespace rpc_wrapper::io {

   using RxPacket = user::rpc::MessageBuffer<_::RxPacketSize>;
   using TxPacket = user::rpc::MessageBuffer<_::TxPacketSize>;

   RxPacket Read(int channel, us_t timeout);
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

   tick_t Time();
   int Delay(tick_t ticks);
   int DelayUntil(tick_t ticks);

} // namespace rpc_wrapper::clock

namespace rpc_wrapper::marklin {

   using _::SwitchState;
   using _::SensorRecording;

   /**
    * @brief
    * Replace a train's sequence with the given serialized sequence. The train
    * ID must be in the `channel` metadata field of the MessageBuffer.
    */
   void ReplaceSequence(_::SerializedSequenceT);

   /**
    * @brief
    * Same as ReplaceSequence, however will block until the sequencer issues the
    * NOTIFY_FINISH command.
    */
   void ReplaceSequenceAndWait(_::SerializedSequenceT);

   void RegisterTrain(int train);

   int SetTrainLocation(int train, char t1, char t2, int id);

   SwitchState GetSwitchState();

   void SetSwitchState(SwitchState);

   void StartRecordingSensors();

   void StopRecordingSensors();

   SensorRecording::Packet DumpSensorRecording(int page);

} // namespace rpc_wrapper::marklin
