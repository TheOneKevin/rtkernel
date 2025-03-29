#include <cstdio>

#include "marklin.h"
#include "user/services.h"
#include "user/thread.h"

void s88_main() {
   user::rpc::client client{user::thread::get_parent_tid()};
   FILE* fp = fopen("/dev/ttyS3", "rw");
   tick_t last_time = 0_ticks;
   while (true) {
      std::putc(0xC0, fp); // Request a sensor reset
      std::putc(0x85, fp); // Send sensor data request
      std::fflush(fp);
      // Now grab the sensor data byte-by-byte
      auto time = user::services::time();
      RawSensorData sensor_data{
            .time = time + 1_ticks /* Adjust for UART latency */
      };
      bool error = false;
      for (int bank = 0; bank < 5; bank++) {
         const int hi = user::services::getc(fp, 1500_ms);
         if(hi < 0) {
            error = true;
            break;
         }
         const int lo = user::services::getc(fp, 1500_ms);
         if (lo < 0) {
            error = true;
            break;
         }
         const uint16_t combined = (hi << 8) | lo;
         sensor_data.data[bank] = combined;
      }
      // If the sensor data is complete, then send it
      if (!error) {
         client.invoke<NotifySensorData>(sensor_data);
      }
      // If we're too fast, just delay a bit
      // if(last_time - time < 1_ticks) {
      //    user::services::delay_until(time + 1_ticks);
      // }
      user::services::delay(1_ticks);
      last_time = time;
   }
}
