#pragma once

#include <stdexcept>

#include "core/constants.h"
#include "rpc_wrapper/marklin.h"

struct Train;

/**
 * @brief Struct of all the sensors reported and the time they're reported.
 * No processing (i.e, edge detection/filtering) is performed.
 */
struct RawSensorData {
   tick_t time;
   uint16_t data[5 /* bank */];
};

/**
 * @brief Ensures that an `optional<T>` has a value, otherwise throw an error
 * and show the error message `message`.
 */
template <typename T>
static void ensure_value(std::optional<T> const& opt, const char* message) {
   if (!opt) {
      throw std::runtime_error{message};
   }
}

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
    * ...
    *
    * @return SerializedSequenceT
    */
   SerializedSequenceT CoroNotify(SequenceCommand::Op, SequenceCommand::CoFunc);

   /**
    * @brief
    * Blocks the caller until the specific sensor is tripped. There is a timeout
    * specified in absolute ticks (with relation to user::services::time()) and
    * an option 8 bits for a payload.
    */
   void WaitForSensor(SensorId, tick_t, uint8_t);

} // namespace seq

/**
 * @brief RPC to notify master of new sensor data
 */
void NotifySensorData(RawSensorData);

/**
 * @brief Global query for if switch states are managed
 */
bool are_switches_managed();

/**
 * @brief Each category of logging that can be enabled via the MARKLIN_LOG_MASK
 * environment variable.
 */
enum class LogType : uint32_t {
   /// @brief Whenever a train reserves a track
   TrackReservation = (1 << 0),
   /// @brief All coroutine actions (create, suspend ...)
   Coroutines = (1 << 1),
   /// @brief Sequencer's currently running instruction
   Sequencer = (1 << 2),
   /// @brief Every sensor tripping, and anyone waiting for sensor
   SensorNotification = (1 << 3),
   /// @brief Train speed and position estimation
   TrainKinematics = (1 << 4),
   /// @brief For whatever logs enabled, enable extra details
   TrackGraphDetails = (1 << 5),
   /// @brief For more verbose train logs
   TrainDetails = (1 << 6),
   /// @brief Whenever the train's follower changes
   TrainFollowers = (1 << 7),
   /// @brief For very verbose train logs that are not too important
   TrainDebug = (1 << 8)
};

/**
 * @brief Check if the given log type is enabled
 */
bool is_log_enabled(LogType ty);

/**
 * @brief
 * Update the switch states to the new state.
 * If `force` is true, then the switch states will be updated regardless of
 * if they changed or not.
 */
void update_switches(seq::SwitchState new_state, bool force);

/**
 * @brief Get the train by its ID. Will throw if the train doesn't exist.
 * 
 * @param id The ID of the train to get
 * @return Train& The train object returned
 */
Train& get_train_by_id(uint8_t id);

void s88_main();
void sequencer_main();
void marklin_master_main(int child_prio);
