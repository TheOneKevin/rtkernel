#include <user/rpc.h>

#include "interface.h"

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

   uint16_t data = 0;
   constexpr int total_bytes = SensorBankNum * BytePerSensor;

   for (int idx = 0; idx < total_bytes; ++idx) {
      uint8_t curr_data = io_server.invoke<Getc>(MARKLIN);

      // The first 8 contacts of the sensor bank (idx / BytePerSensor)
      if (idx % BytePerSensor == 0) {
         data = curr_data << 8;
         continue;
      }
      // The last 8 contacts of the sensor bank (idx / BytePerSensor)
      data |= curr_data;

      // Notify the display
      display.invoke<NotifyDisplay>(DisplayEvent{
            .type = DisplayType::Sensor,
            .sensor{
                  .curr_bank = (uint8_t)(idx / BytePerSensor),
                  .data = data,
            },
      });
   }
}

void main() {
   rpc::server server;

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};
   // name_server.invoke<RegisterAs>(TrainSensorName);
   name_server.invoke<RegisterAs>(TaskName{"train_sensor"});

   // Get clock server from the name server
   // tid_t clock_tid = name_server.invoke<WhoIs>(ClockServerName);
   tid_t clock_tid = name_server.invoke<WhoIs>(TaskName{"clockd"});
   clock_server.set_tid(clock_tid);

   // Get IO server from the name server
   // tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   tid_t io_tid = name_server.invoke<WhoIs>(TaskName{"iod"});
   io_server.set_tid(io_tid);

   // Get Display from the name server
   // tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   tid_t display_tid = name_server.invoke<WhoIs>(TaskName{"display"});
   display.set_tid(display_tid);

   while (true) {
      // Update sensor every 5 ticks
      clock_server.invoke<Delay>(5);
      update_sensor();
   }
}
