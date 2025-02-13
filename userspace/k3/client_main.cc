#include <user/thread.h>

#include "interface.h"
#include "user/rpc.h"

void main() {
   auto parent = user::thread::get_parent_tid();
   auto nameserver = user::rpc::client{parent}.invoke<get_nameserver>();
   assert(nameserver > 0, "Failed to get nameserver");
   user::print("Got nameserver: %ld\r\n", nameserver);
   auto res = user::rpc::client{nameserver}.invoke<register_as>(TaskName{.name = "k3client"});
   assert(res == 0, "Failed to register as k3client");
   auto tid = user::rpc::client{nameserver}.invoke<who_is>(TaskName{.name = "k3client"});
   user::print("Nameserver reported %ld\r\n", tid);
   assert(tid == user::thread::get_tid(), "Failed to find k3client");
}
