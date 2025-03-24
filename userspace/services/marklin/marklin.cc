#include <user/rpc.h>

#include <charconv>
#include <stdexcept>
#include <system_error>

#include "marklin.h"
#include "user/thread.h"

using namespace user;

void main() {
   if (thread::argc() != 2) {
      throw std::invalid_argument{"expected 1 argument only"};
   }
   // Fetch the first argument and compare
   auto arg1 = thread::argv(1);
   if (arg1 == "sequencer") {
      sequencer_main();
   } else if (arg1 == "s88poll") {
      s88_main();
   } else {
      int child_priority;
      auto result = std::from_chars(arg1.data(), arg1.data() + arg1.size(), child_priority);
      if (result.ec == std::errc::invalid_argument) {
         throw std::invalid_argument{"expect 1st argument to be an integer"};
      }
      marklin_master_main(child_priority);
   }
}
