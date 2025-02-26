#include <user/rpc.h>
#include <user/syscalls.h>
#include <user/thread.h>

#include "services/interface.h"

using namespace user;

void main() {
   auto clockserver_tid = user::thread::get_parent_tid();
   rpc::client client{clockserver_tid};
   while (true) {
      auto new_time = user::syscalls::AwaitEvent(syscalls::Event::UPDATE_TIME);
      client.invoke<UpdateTime>((int)new_time);
   }
}
