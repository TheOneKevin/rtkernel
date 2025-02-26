#include <cxx/hash_map.h>
#include <user/rpc.h>

#include "services/interface.h"

static user::rpc::server server{};
static cxx::HashMap<const char*, tid_t, 32> name_to_tid;

int RegisterAs(TaskName name) {
   if (name_to_tid.find(name.name)) {
      return -1;
   }
   user::log("Nameserver registered %s = %ld\r\n", name.name, server.sender_tid());
   name_to_tid.insert(name.name, server.sender_tid());
   return 0;
}

tid_t WhoIs(TaskName name) {
   auto task = name_to_tid.find(name.name);
   if (!task) return tid_t::INVALID;
   return task->value;
}

void main() {
   server.add_handler<RegisterAs>();
   server.add_handler<WhoIs>();
   while (true) server.listen_once();
}
