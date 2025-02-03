#include <libkernel/stdio.h>
#include <user/name_server.h>
#include <user/thread.h>

void rps_server();
void rps_client1();
void rps_client2();
void rps_client3();

extern "C" [[noreturn]] void entry_thread() {
   // 1. Create a name server
   user::NameServer& name_server = user::NameServer::getInstance();

   // 2. Create a RPS server with priority 0
   int server_tid = user::thread::create(0, rps_server);
   name_server.register_name("rps_server", server_tid);
   libkernel::out("RPS Server created\r\n");

   // 3. Create following RPS clients
   //    The first two clients play the game first
   //    The last client joins the game after anyone of the first two clients exits
   int client1_tid = user::thread::create(1, rps_client1);
   int client2_tid = user::thread::create(1, rps_client2);
   int client3_tid = user::thread::create(2, rps_client3);

   name_server.register_name("rps_client1", client1_tid);
   name_server.register_name("rps_client2", client2_tid);
   name_server.register_name("rps_client3", client3_tid);

   libkernel::out("RPS Client 1 (Thread %d) created with priority 1\r\n", client1_tid);
   libkernel::out("RPS Client 2 (Thread %d) created with priority 1\r\n", client2_tid);
   libkernel::out("RPS Client 3 (Thread %d) created with priority 2\r\n", client3_tid);

   // 4. Exit the current thread
   user::thread::exit();
}
