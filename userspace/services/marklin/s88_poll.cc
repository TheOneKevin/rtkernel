#include <cstdio>

#include "marklin.h"
#include "user/services.h"
#include "user/thread.h"

void s88_main() {
   user::rpc::client client{user::thread::get_parent_tid()};
   FILE* fp = fopen("/dev/ttyS3", "rw");
   while (true) {
      // De-bounce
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
      } else {
         // user::log("S88 ERROR!\r\n");
         // If there's an error, drain the rest of the buffer
         // int res = 0xFF;
         // while (res > 0) res = user::services::getc(fp, 10_ms);
      }
   }
}
