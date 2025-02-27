#include <cxx/utility.h>

#include "interface.h"
#include "ui_data.inc"

using namespace user;

static rpc::client io_server{tid_t::INVALID};

static void _print_fn(char c, char**) { io_server.invoke<Putc>(0, c); }

static int my_printf(const char* fmt, ...) {
   va_list args;
   va_start(args, fmt);
   int ret = -1;
   ret = cxx::vformat<_print_fn>(nullptr, fmt, args);
   va_end(args);
   return ret;
}

static inline void move_cursor(const Point& coords) {
   my_printf("\033[%d;%dH", coords.row, coords.col);
}

static inline void clear_from_cursor() { my_printf("\033[K"); }

static inline void save_cursor_pos() { my_printf("\033[s"); }

static inline void restore_cursor_pos() { my_printf("\033[u"); }

int NotifyDisplay(DisplayEvent event) {
   switch (event.type) {
      case DisplayType::IdleTime:
         save_cursor_pos();
         move_cursor(idle_coords);
         my_printf(event.console);
         restore_cursor_pos();
         break;
      case DisplayType::Uptime:
         save_cursor_pos();
         move_cursor(uptime_coords);
         my_printf(event.console);
         restore_cursor_pos();
         break;
      case DisplayType::Prompt:
         if (event.console[0] == '\r' || event.console[0] == '\n') {
            move_cursor(cmd_left_coords);
            clear_from_cursor();
            move_cursor(cmd_right_coords);
            my_printf("|");
            move_cursor(cmd_left_coords);
         } else {
            my_printf(event.console);
         }
         break;
      case DisplayType::Result:
         save_cursor_pos();
         move_cursor(result_left_coords);
         clear_from_cursor();
         my_printf(event.console);
         move_cursor(result_right_coords);
         my_printf("|");
         restore_cursor_pos();
         break;
      case DisplayType::Switch:
         break;
      case DisplayType::Sensor:
         save_cursor_pos();
         move_cursor(sensor_locations[event.sensor.curr_bank]);
         my_printf("Bank %d: %04x", event.sensor.curr_bank, event.sensor.data);
         restore_cursor_pos();
         break;
   }

   return 0;
}

void main() {
   rpc::server server;
   server.add_handler<NotifyDisplay>();

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};
   // name_server.invoke<RegisterAs>(DisplayName);
   name_server.invoke<RegisterAs>(TaskName{"display"});

   // Get IO server from the name server
   // tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   tid_t io_tid = name_server.invoke<WhoIs>(TaskName{"iod"});
   io_server.set_tid(io_tid);

   // Draw the track UI
   my_printf(initial_screen_buffer);

   while (true) server.listen_once();
}
