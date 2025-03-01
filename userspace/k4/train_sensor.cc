#include <cxx/sprintf.h>
#include <cxx/units.h>
#include <user/rpc.h>

#include "interface.h"
#include "services/interface.h"
#include "ui_data.h"

using namespace user;

constexpr int SensorBankNum = 5;
constexpr int BytePerSensor = 2;

static rpc::client clock_server{tid_t::INVALID};
static rpc::client io_server{tid_t::INVALID};
static rpc::client display{tid_t::INVALID};

void update_sensor() {
   // Reset all sensors
   io_server.invoke<Putc>(MARKLIN, (char)192);
   // Send Request
   io_server.invoke<Putc>(MARKLIN, (char)(128 + SensorBankNum));

   DisplayPayload payload{.buffer{}};
   LineBufferBuilder builder{(uint8_t *)&payload.buffer, sizeof(payload.buffer)};

   uint16_t data = 0;
   constexpr int total_bytes = SensorBankNum * BytePerSensor;

   for (int idx = 0; idx < total_bytes; ++idx) {
      uint8_t curr_data = io_server.invoke<GetcTimeout>(MARKLIN, (int)10_ms);

      // The first 8 contacts of the sensor bank (idx / BytePerSensor)
      if (idx % BytePerSensor == 0) {
         data = (curr_data << 8);
         continue;
      }
      // The last 8 contacts of the sensor bank (idx / BytePerSensor)
      data |= curr_data;

      // No sensors triggered for this bank, skip updating
      if (data == 0) continue;

      uint8_t curr_bank = idx / BytePerSensor;
      builder.moveCursor(sensor_locations[curr_bank]);
      builder.clearLine();

      for (int jdx = 0; jdx < 16; ++jdx) {
         if (data & (1 << (15 - jdx))) {
            builder.printf("%d ", jdx + 1);
         }
      }

      builder.moveCursor(sensor_end_locations[curr_bank]);
      builder.add('|');
      builder.finalize();
      display.invoke<NotifyDisplay>(payload);
      builder.reset();
   }
}

void main() {
   rpc::server server;

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};

   // Get clock server from the name server
   tid_t clock_tid = name_server.invoke<WhoIs>(ClockServerName);
   clock_server.set_tid(clock_tid);

   // Get IO server from the name server
   tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   io_server.set_tid(io_tid);

   // Get Display from the name server
   tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   display.set_tid(display_tid);

   while (true) {
      // Update sensor every 5 ticks
      clock_server.invoke<Delay>(5);
      update_sensor();
   }
}
