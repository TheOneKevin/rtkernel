#include <user/rpc.h>
#include <user/syscalls.h>
#include <user/thread.h>

#include "interface.h"

void main() {
   int clockserver_tid = user::thread::get_parent_tid();
   user::rpc::client client{clockserver_tid};

   while (true) {
      int update_time_event = (int)user::syscalls::Event::UPDATE_TIME;
      auto new_time = user::syscalls::AwaitEvent(update_time_event);
      client.invoke<UpdateTime>((int)new_time);
   }
}
