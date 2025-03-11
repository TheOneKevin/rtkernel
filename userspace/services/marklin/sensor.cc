#include <user/services.h>

#include <cstring>

#include "marklind.h"

using namespace marklin::sensor;

static Data sensor_data{};
static int last_trigger_time[SensorNum];

void marklin::sensor::init() { std::memset(last_trigger_time, 0, sizeof(last_trigger_time)); }

void marklin::sensor::update_data(Data& data) { sensor_data = data; }

bool marklin::sensor::is_sensor_triggered(Sensor sensor) {
   if (sensor == Sensor::UNKNOWN) return false;
   int bank = static_cast<int>(sensor) / SensorsPerBank;
   int idx = static_cast<int>(sensor) % SensorsPerBank + 1;

   bool triggered = (sensor_data.data[bank] >> (15 - (idx - 1))) & 1;
   if (!triggered) return false;

   // Debounce
   int curr_time = user::services::time();
   int sensor_idx = bank * SensorsPerBank + idx - 1;
   int last_time = last_trigger_time[sensor_idx];
   last_trigger_time[sensor_idx] = curr_time;
   if (curr_time - last_time < debounce_threshold) {
      return false;
   }

   return triggered;
}
