#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

void main() {
   auto& server = initd_system_start();
   auto id = thread::create(2, "bin/tests/marklinctl_client");
   assert(id != tid_t::INVALID, "Failed to create test");
   while (true) server.listen_once();
}
