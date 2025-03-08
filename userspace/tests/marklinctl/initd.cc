#include <user/rpc.h>

#include "rpc_wrapper/interface.h"

using namespace user;

void main() {
   InitdSystemStart();
   thread::create(2, "bin/tests/marklinctl_client");
   while (true) rpc::server().listen_once();
}
