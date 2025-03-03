#include <user/assert.h>
#include <user/print.h>
#include <user/rpc.h>

#include "interface.h"
#include "services/interface.h"

using namespace user;

static tid_t my_tid = tid_t::INVALID;
rpc::client server{tid_t::INVALID};

#define CLIENT3LOG(fmt, ...) user::print("[RPS_Client3 (TID: %d)] " fmt, my_tid, ##__VA_ARGS__)

static void send_play_to_server(Play play, int round) {
   auto result = server.invoke<ClientPlay>(my_tid, play);
   assert(!result.is_rtcode, "Expecting a round result");
   CLIENT3LOG("Round %d: Self play: %s, Opponent play: %s, Result: %s\r\n", round,
              Play_to_string(result.round_result.self, "UNKNOWN"),
              Play_to_string(result.round_result.opponent, "UNKNOWN"),
              Result_to_string(result.round_result.result, "UNKNOWN"));
}

void main() {
   my_tid = user::thread::get_tid();
   CLIENT3LOG("Starts\r\n");

   // Get the server's tid
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   tid_t server_tid = rpc::client{ns_tid}.invoke<WhoIs>(RpsServerName);
   server.set_tid(server_tid);

   // Register to the game
   server.invoke<RegisterToGame>(my_tid);

   // Play the game for four rounds
   send_play_to_server(Play::SCISSORS, 1);
   send_play_to_server(Play::PAPER, 2);
   send_play_to_server(Play::ROCK, 3);

   // At this point, client 2 should already exit, client 3's next play should
   // receive a message indicating that the opponent has exited
   auto result = server.invoke<ClientPlay>(my_tid, Play::ROCK);
   assert(result.is_rtcode, "Expecting a RT code");
   assert(result.rtcode == RTcode::EXIT, "Server didn't notify this thread to exit properly");
   CLIENT3LOG("Opponent has exited\r\n");

   // Register for a new game
   server.invoke<RegisterToGame>(my_tid);

   // Play the game for two rounds
   send_play_to_server(Play::PAPER, 1);
   send_play_to_server(Play::ROCK, 2);

   // Exit the game
   server.invoke<ClientExit>(my_tid);
   CLIENT3LOG("Exit the game\r\n");

   CLIENT3LOG("Exits\r\n");
   user::thread::exit();
}
