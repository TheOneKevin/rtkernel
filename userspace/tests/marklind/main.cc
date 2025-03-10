#include "rpc_wrapper/interface.h"
#include "user/rpc.h"
#include "user/services.h"

using namespace user;
using namespace rpc_wrapper::marklin;

void main() {
   auto& client = services::who_is("/dev/marklin");
   client.invoke<SetTrainSpeed>(12, 5);
}