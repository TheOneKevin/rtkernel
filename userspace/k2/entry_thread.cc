#include <libkernel/stdio.h>
#include <user/name_server.h>
#include <user/thread.h>

void rps_server();
void rps_client1();
void rps_client2();
void rps_client3();

extern "C" [[noreturn]] void entry_thread() {
   // 1. Start the name server
   user::name_server::start();

   // 2. Create a RPS server with priority 1
   int server_tid = user::thread::create(1, rps_server);
   libkernel::out("RPS Server (Thread %d) created with priority 1\r\n", server_tid);

   user::name_server::register_as("rps_server");
   libkernel::out("RPS Server registered in the name server\r\n");

   // 3. Create following RPS clients
   //    Client 1 and 2 play a game first
   //    Then Client 1 exits, and Client 3 plays a new game
   int client1_tid = user::thread::create(2, rps_client1);
   libkernel::out("RPS Client 1 (Thread %d) created with priority 2\r\n", client1_tid);
   int client2_tid = user::thread::create(3, rps_client2);
   libkernel::out("RPS Client 2 (Thread %d) created with priority 3\r\n", client2_tid);
   int client3_tid = user::thread::create(3, rps_client3);
   libkernel::out("RPS Client 3 (Thread %d) created with priority 4\r\n", client3_tid);
   
   user::name_server::register_as("rps_client1");
   libkernel::out("RPS Client 1 registered in the name server\r\n");
   user::name_server::register_as("rps_client2");
   libkernel::out("RPS Client 2 registered in the name server\r\n");
   user::name_server::register_as("rps_client3");
   libkernel::out("RPS Client 3 registered in the name server\r\n");

   // 4. Exit the current thread
   user::thread::exit();
}
