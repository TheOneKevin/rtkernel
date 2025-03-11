#include <cstdio>

#include "rpc_wrapper/interface.h"
#include "user/rpc.h"
#include "user/services.h"

using namespace user;
using namespace rpc_wrapper::marklin;

void main() {
   auto& client = services::who_is("/dev/marklin");
   client.invoke<Init>();
   client.invoke<LocateTrain>(54);

   std::printf("Send cmd\r\n");
   // client.invoke<SetTrainSpeed>(54, 14);
}