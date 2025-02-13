#include <user/print.h>
#include <user/rpc.h>

#include "interface.h"

int my_rpc_function(int x, int y) { return x + y; }

void main() {
   user::print("Hello from server!\r\n");
   user::rpc::server server{};
   server.add_handler<my_rpc_function>();
   server.listen_once();
}
