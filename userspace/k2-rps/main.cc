#include <user/name_server.h>
#include <user/print.h> 
#include <user/thread.h>

void main() {
   // 1. Start the name server
   // user::name_server::start();

   // 2. Create a RPS server with priority 5
   int server_tid = user::thread::create(5, "bin/k2_rps_server.elf");
   user::print("RPS Server (thread %d) created with priority 5\r\n", server_tid);

   // 3. Create following RPS clients
   //    Client 2 and 3 play a game first
   //    Then Client 2 exits, and Client 1 plays a new game
   int client1_tid = user::thread::create(4, "bin/k2_rps_client1.elf");
   user::print("RPS Client 1 (thread %d) created with priority 4\r\n", client1_tid);
   int client2_tid = user::thread::create(2, "bin/k2_rps_client2.elf");
   user::print("RPS Client 2 (thread %d) created with priority 2\r\n", client2_tid);
   int client3_tid = user::thread::create(3, "bin/k2_rps_client3.elf");
   user::print("RPS Client 3 (thread %d) created with priority 3\r\n", client3_tid);

   // 4. Exit the current thread
   user::print("Entry thread exits\r\n");
   user::thread::exit();
}
