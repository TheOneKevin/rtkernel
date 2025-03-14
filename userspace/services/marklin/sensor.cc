#include <user/services.h>

#include "marklind.h"

using namespace marklin::sensor;

static Data sensor_data{};
static std::array<int, SensorNum> last_trigger_time;

void marklin::sensor::init() {
   sensor_data.fill(0);
   last_trigger_time.fill(0);
}

void marklin::sensor::update_data(const Data& data) { 
   sensor_data.fill(0);
   sensor_data = data;
}

bool marklin::sensor::is_sensor_triggered(Sensor sensor) {
   if (sensor == Sensor::LAST_MEMBER) return false;
   int bank = static_cast<int>(sensor) / SensorsPerBank;
   int idx = static_cast<int>(sensor) % SensorsPerBank + 1;

   bool triggered = (sensor_data[bank] >> (15 - (idx - 1))) & 1;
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
