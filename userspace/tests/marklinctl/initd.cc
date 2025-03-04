#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

void main() {
   InitdSystemStart();
   auto id = thread::create(2, "bin/tests/marklinctl_client");
   assert(id != tid_t::INVALID, "Failed to create test");
   while (true) rpc::server().listen_once();
}
