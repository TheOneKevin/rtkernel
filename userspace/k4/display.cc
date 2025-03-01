#include <cxx/utility.h>

#include "interface.h"
#include "ui_data.h"

using namespace user;

static rpc::client io_server{tid_t::INVALID};
static rpc::server server;

static void _print_fn(char c, char**) { io_server.invoke<Putc>(0, c); }

int my_printf(const char* fmt, ...) {
   va_list args;
   va_start(args, fmt);
   int ret = -1;
   ret = cxx::vformat<_print_fn>(nullptr, fmt, args);
   va_end(args);
   return ret;
}

int NotifyDisplay(DisplayPayload payload) {
   my_printf(payload.buffer);
   return 0;
}

void main() {
   server.add_handler<NotifyDisplay>();

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};
   name_server.invoke<RegisterAs>(DisplayName);

   // Get IO server from the name server
   tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   io_server.set_tid(io_tid);

   // Draw the track UI
   my_printf(initial_screen_buffer);

   while (true) server.listen_once();
}
