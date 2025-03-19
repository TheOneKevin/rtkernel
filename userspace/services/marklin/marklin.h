#pragma once

#include "rpc_wrapper/marklin.h"

struct RawSensorData {
   tick_t time;
   uint16_t data[5 /* bank */];
};

/**
 * @brief Namespace of sequencer command RPC handlers
 */
namespace seq {
   using namespace rpc_wrapper::marklin::_;

   /**
    * @brief
    * Set train speed to given speed level.
    * The train ID will be deduced from the calling sequencer.
    *
    * @param speed
    */
   void SetTrainSpeed(unsigned speed);

   /**
    * @brief
    * Request a new sequence of the given type. The master will block until the
    * new sequence is ready.
    *
    * @return SerializedSequenceT
    */
   SerializedSequenceT GetNewSequence(SequenceCommand::Type);

   /**
    * @brief
    * Blocks the caller until the specific sensor is tripped.
    */
   void WaitForSensor(SensorId);

   /**
    * @brief 
    * Unblocks all callers waiting for this command to execute.
    */
   void NotifyFinish();

} // namespace seq

/**
 * @brief RPC to notify master of new sensor data
 */
void NotifySensorData(RawSensorData);

void s88_main();
void sequencer_main();
void marklin_master_main(int child_prio);
