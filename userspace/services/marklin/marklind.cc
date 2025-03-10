#include "marklind.h"

#include <user/rpc.h>
#include <user/services.h>
#include <user/thread.h>

#include <charconv>

#include "rpc_wrapper/interface.h"

using namespace user;

void rpc_wrapper::marklin::SetTrainSpeed(int train, int speed) {
   // Put logic here... You will want to remove the user::log after
   user::log("Setting train %d to speed %d\r\n", train, speed);
}

void main() {
   if (thread::argc() == 2) {
      // If there is 1 argument, run the server. The argument will be the
      // children's priority.
      int prio = NotifierPriority;
      auto arg1 = thread::argv(1);
      auto result = std::from_chars(arg1.data(), arg1.data() + arg1.size(), prio);
      if (result.ec == std::errc::invalid_argument) {
         throw std::invalid_argument{"marklind expects 1st argument to be an integer"};
      }
      user::log("Running 1 dummy sub-process with priority %d\r\n", prio);
      thread::args child_args{};
      thread::create(prio, user::thread::current_name(), child_args);

      // Start the server here
      rpc::server().add_handler<rpc_wrapper::marklin::SetTrainSpeed>();
      services::register_as("/dev/marklin");
      while (true) rpc::server().listen_once();
   } else {
      // Otherwise, run the child process
      user::log("Hello from child!\r\n");
   }
}
