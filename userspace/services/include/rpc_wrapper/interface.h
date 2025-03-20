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

   RxPacket Read(int offset, int channel, us_t timeout);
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
   using _::TrainControl;
   using _::GlobalState;
   using _::NodeId;

   void ReplaceSequence(_::SerializedSequenceT);

   void ReplaceSequenceAndWait(_::SerializedSequenceT);

   /**
    * @brief Registers train `train_id` and locate it at `node`. If `train_id`
    * exists (i.e., has a sequencer), it merely re-locates the train to `node`.
    */
   int RegisterTrain(int train_id, NodeId node);

   /**
    * @brief Queries the global track state summary, including all the train's
    * telemetry. See struct `GlobalState` for more information.
    */
   GlobalState QueryState();

   /**
    * @brief Control a train with an operation based on the`ctl` parameter.
    * See struct `TrainControl` for more information.
    */
   void ControlTrain(TrainControl ctl);

   /**
    * @brief Set the switch states. If `managed` is true, then routing is
    * managed by the Marklin server. Otherwise, the user may control the
    * switches. When exiting managed mode, all train routes are erased, and the
    * switches are forcibly set. This may be dangerous.
    */
   void ControlSwitches(bool managed, SwitchState);

   // Telemetry ...

   void StartRecordingSensors();
   void StopRecordingSensors();
   SensorRecording::Packet DumpSensorRecording(int page);

} // namespace rpc_wrapper::marklin
