#include <cxx/sprintf.h>
#include <cxx/utility.h>

#include "interface.h"
#include "ui_data.h"

using namespace user;

constexpr uint32_t ticks_per_ds = 10;
constexpr uint32_t ticks_per_sec = 10 * ticks_per_ds;
constexpr uint32_t ticks_per_min = 60 * ticks_per_sec;

void main() {
   // Get name server from initd
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};

   // Get clock server from the name server
   tid_t clock_tid = name_server.invoke<WhoIs>(ClockServerName);
   rpc::client clock_server{clock_tid};

   // Get Display from the name server
   tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   rpc::client display{display_tid};

   // Create the display payload and linebuffer builder beforehand
   DisplayPayload payload{.buffer{}};
   LineBufferBuilder builder{(uint8_t*)&payload.buffer, sizeof(payload.buffer)};

   while (true) {
      clock_server.invoke<Delay>(5);
      uint32_t curr_tick = clock_server.invoke<Time>();
      uint32_t curr_min = curr_tick / ticks_per_min;
      uint32_t curr_sec = (curr_tick / ticks_per_sec) % 60;
      uint32_t curr_ds = (curr_tick / ticks_per_ds) % 10;
      builder.moveCursor(uptime_coords);
      builder.printf("%02d:%02d:%02d", curr_min, curr_sec, curr_ds);
      builder.finalize();
      display.invoke<NotifyDisplay>(payload);
      builder.reset();
   }
}
