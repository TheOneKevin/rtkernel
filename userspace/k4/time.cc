#include <cxx/sprintf.h>
#include <cxx/utility.h>

#include "interface.h"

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
   // tid_t clock_tid = name_server.invoke<WhoIs>(ClockServerName);
   tid_t clock_tid = name_server.invoke<WhoIs>(TaskName{"clockd"});
   rpc::client clock_server{clock_tid};

   // Get Display from the name server
   // tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   tid_t display_tid = name_server.invoke<WhoIs>(TaskName{"display"});
   rpc::client display{display_tid};

   while (true) {
      uint32_t curr_tick = clock_server.invoke<Time>();
      uint32_t curr_min = curr_tick / ticks_per_min;
      uint32_t curr_sec = (curr_tick / ticks_per_sec) % 60;
      uint32_t curr_ds = (curr_tick / ticks_per_ds) % 10;
      auto event = DisplayEvent{
            .type = DisplayType::Uptime,
            .console{},
      };
      cxx::sprintf(event.console, "%02d:%02d:%d", curr_min, curr_sec, curr_ds);
      display.invoke<NotifyDisplay>(event);
   }
}
