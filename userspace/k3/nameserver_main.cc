#include <cxx/hash_map.h>
#include <user/rpc.h>

#include "interface.h"

static user::rpc::server server{};
static cxx::HashMap<const char*, tid_t, 32> name_to_tid;

int register_as(TaskName name) {
   if (name_to_tid.find(name.name)) {
      return -1;
   }
   user::print("Nameserver registered %s = %ld\r\n", name.name, server.sender_tid());
   name_to_tid.insert(name.name, server.sender_tid());
   return 0;
}

tid_t who_is(TaskName name) {
   auto task = name_to_tid.find(name.name);
   if (!task) return -1;
   return task->value;
}

void main() {
   server.add_handler<register_as>();
   server.add_handler<who_is>();
   while (true) server.listen_once();
}
