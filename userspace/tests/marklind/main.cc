#include <cstdio>

#include "rpc_wrapper/interface.h"
#include "user/rpc.h"
#include "user/services.h"

using namespace user;
using namespace rpc_wrapper::marklin;

void main() {
   auto& client = services::who_is("/dev/marklin");
   client.invoke<LocateTrain>(55);

   std::printf("Train go\r\n");
   client.invoke<SetTrainSpeed>(55, 14);

   user::services::delay(1000);

   client.invoke<SetTrainSpeed>(55, 0);
   std::printf("Train stop\r\n");
}