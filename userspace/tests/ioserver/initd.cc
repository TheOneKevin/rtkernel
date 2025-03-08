#include <user/rpc.h>

#include "rpc_wrapper/interface.h"

using namespace user;

void main() {
   InitdSystemStart();
   auto id = thread::create(2, "bin/tests/ioserver_client");
   while (true) rpc::server().listen_once();
}