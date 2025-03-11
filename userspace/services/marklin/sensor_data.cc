#include <user/rpc.h>
#include <user/services.h>

#include <cstdio>

#include "marklind.h"

using namespace marklin;
using namespace marklin::sensor;

static FILE* MARKLIN = nullptr;
static sensor::Data sensor_data;

static void poll_sensor_data() {
   // Reset all sensors (both Marklin and us)
   std::putc(192, MARKLIN);
   std::fflush(MARKLIN);
   sensor_data.fill(0);

   // Send Request
   std::putc((128 + SensorBankNum), MARKLIN);
   std::fflush(MARKLIN);

   // Retrieve sensor data
   for (int idx = 0; idx < SensorBytes; ++idx) {
      uint8_t bank = idx / BytesPerSensor;
      uint8_t data = user::services::getc(MARKLIN, 10_ms);
      // if (data != 0) user::log("Bank %d, idx %d, Got 1 byte: %d\r\n", bank, idx, data);
      if (idx % BytesPerSensor == 0) {
         sensor_data[bank] |= (data << 8);
      } else {
         sensor_data[bank] |= data;
      }
   }
}

void marklin::sensor_data_main() {
   tid_t marklind_tid = user::thread::get_parent_tid();
   user::rpc::client marklind{marklind_tid};
   // FIXME(kevin): should not using who_is to ensure the service exists
   user::services::who_is("/dev/ttyS3");
   MARKLIN = fopen("/dev/ttyS3", "rw");
   user::log("Sensor data service started\r\n");

   while (true) {
      user::services::delay(5);
      poll_sensor_data();
      marklind.invoke<_::UpdateSensorData>(sensor_data);
   }
}
