#include <cxx/linked_list.h>
#include <user/print.h>
#include <user/rpc.h>

#include "interface.h"

using namespace user;

constexpr int MaxClientNum = 10;
static tid_t my_tid = tid_t::INVALID;

#define SERVERLOG(fmt, ...) user::print("[RPS_Server (TID: %d)] " fmt, my_tid, ##__VA_ARGS__)

enum class State { WAITING, PLAYED, EXITED };

struct RPSClient : public cxx::IntrusiveListNode<RPSClient> {
   tid_t tid;
   State state;
   Play play;
};

static int rounds = 1;
static RPSClient* player1 = nullptr;
static RPSClient* player2 = nullptr;
static cxx::IntrusiveList<RPSClient> rps_client_queue;
static cxx::IntrusiveList<RPSClient> rps_client_freelist;

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static void check_and_exit_ack() {
   if (player1 && player1->state == State::EXITED) {
      rpc::defer_reply(player1->tid, RT{.is_rtcode = true, .rtcode = RTcode::EXIT});
      rps_client_freelist.push_back(player1);
      player1 = nullptr;
      SERVERLOG("Notify Player 1 to exit\r\n");
   }

   if (player2 && player2->state == State::EXITED) {
      rpc::defer_reply(player2->tid, RT{.is_rtcode = true, .rtcode = RTcode::EXIT});
      rps_client_freelist.push_back(player2);
      player2 = nullptr;
      SERVERLOG("Notify Player 2 to exit\r\n");
   }
}

static void check_and_start_game() {
   if (!player1 || !player2) return;

   rpc::defer_reply(player1->tid, 0);
   rpc::defer_reply(player2->tid, 0);
   SERVERLOG("Game starts. Player 1: thread %d, Player 2: thread %d\r\n", player1->tid,
             player2->tid);
}

static void play_round() {
   if (!player1 || player1->state == State::WAITING) return;
   if (!player2 || player2->state == State::WAITING) return;

   Play play1 = player1->play;
   Play play2 = player2->play;

   if (play1 == play2) {
      rpc::defer_reply(player1->tid,
                       RT{.is_rtcode = false, .round_result = {play1, play2, Result::TIE}});
      rpc::defer_reply(player2->tid,
                       RT{.is_rtcode = false, .round_result = {play2, play1, Result::TIE}});
      SERVERLOG("Round %d: Player 1 played %s, Player 2 played %s. Tie.\r\n", rounds,
                Play_to_string(play1, "UNKNOWN"), Play_to_string(play2, "UNKNOWN"));

   } else if ((play1 == Play::ROCK && play2 == Play::SCISSORS) ||
              (play1 == Play::PAPER && play2 == Play::ROCK) ||
              (play1 == Play::SCISSORS && play2 == Play::PAPER)) {
      rpc::defer_reply(player1->tid,
                       RT{.is_rtcode = false, .round_result = {play1, play2, Result::WIN}});
      rpc::defer_reply(player2->tid,
                       RT{.is_rtcode = false, .round_result = {play2, play1, Result::LOSE}});
      SERVERLOG("Round %d: Player 1 played %s, Player 2 played %s. Player 1 wins\r\n", rounds,
                Play_to_string(play1, "UNKNOWN"), Play_to_string(play2, "UNKNOWN"));

   } else {
      rpc::defer_reply(player1->tid,
                       RT{.is_rtcode = false, .round_result = {play1, play2, Result::LOSE}});
      rpc::defer_reply(player2->tid,
                       RT{.is_rtcode = false, .round_result = {play2, play1, Result::WIN}});
      SERVERLOG("Round %d: Player 1 played %s, Player 2 played %s. Player 2 wins\r\n", rounds,
                Play_to_string(play1, "UNKNOWN"), Play_to_string(play2, "UNKNOWN"));
   }

   // Now both players are waiting for the next round
   player1->state = State::WAITING;
   player2->state = State::WAITING;

   // Start the next round
   rounds++;
}

static inline void try_get_next_player() {
   if (player1 && player2) return;
   if (rps_client_queue.empty()) return;

   if (!player1) {
      player1 = rps_client_queue.pop_front();
      SERVERLOG("Thread %d goes up as Player 1\r\n", player1->tid);
   } else {
      player2 = rps_client_queue.pop_front();
      SERVERLOG("Thread %d goes up as Player 2\r\n", player2->tid);
   }
}

//===----------------------------------------------------------------------===//
// Public API
//===----------------------------------------------------------------------===//

RT RegisterToGame(tid_t tid) {
   check_and_exit_ack();

   RPSClient* client = rps_client_freelist.pop_front();
   assert(client, "No more free RPSClient object");
   client->tid = tid;

   if (player1 && player2) {
      rps_client_queue.push_back(client);
      SERVERLOG("Thread %d sign up and is added to queue\r\n", tid);
      return {.is_rtcode = true, .rtcode = RTcode::OK};
   }

   if (!player1) {
      player1 = client;
      SERVERLOG("Thread %d joined the game as player 1\r\n", tid);
   } else {
      player2 = client;
      SERVERLOG("Thread %d joined the game as player 2\r\n", tid);
   }

   check_and_start_game();

   return {.is_rtcode = true, .rtcode = RTcode::OK};
}

RT ClientPlay(tid_t tid, enum Play play) {
   check_and_exit_ack();

   // Game is not started yet
   if (!player1 || !player2) return {.is_rtcode = true, .rtcode = RTcode::GAME_NOT_STARTED};

   RPSClient* player = nullptr;
   const char* player_name = nullptr;

   if (player1->tid == tid) {
      player = player1;
      player_name = "Player 1";
   } else if (player2->tid == tid) {
      player = player2;
      player_name = "Player 2";
   } else {
      // The player is not in the game
      return {.is_rtcode = true, .rtcode = RTcode::PLAYER_NOT_IN_GAME};
   }

   player->play = play;
   player->state = State::PLAYED;
   SERVERLOG("%s (TID: %d) played %s\r\n", player_name, tid, Play_to_string(play, "UNKNOWN"));

   play_round();

   return {.is_rtcode = true, .rtcode = RTcode::OK};
}

RT ClientExit(tid_t tid) {
   bool is_player1 = (player1 && player1->tid == tid);
   bool is_player2 = (player2 && player2->tid == tid);

   if (!is_player1 && !is_player2) {
      // Caller exits when in the queue
      RPSClient* leave_client = nullptr;
      for (auto* client : rps_client_queue) {
         if (client->tid == tid) leave_client = client;
      }
      rps_client_queue.remove(leave_client);
      rps_client_freelist.push_back(leave_client);
      SERVERLOG("Thread %d exits from the queue\r\n", tid);

   } else if (is_player1) {
      // If player 1 exits first, we need to notify player 2 to exit.
      // Otherwise player 2 has already exited and we don't need to do anything
      if (player1->state != State::EXITED && player2) {
         // We cannot directly reply to player 2 since we are not sure we have
         // received anything from it. Thus mark it as exit and reply to it once
         // we receive from it
         player2->state = State::EXITED;
      }

      rps_client_freelist.push_back(player1);
      player1 = nullptr;
      SERVERLOG("Thread %d (as player 1) exits from the game\r\n", tid);

   } else if (is_player2) {
      // Similar to the case of player 1
      if (player2->state != State::EXITED && player1) {
         player1->state = State::EXITED;
      }

      rps_client_freelist.push_back(player2);
      player2 = nullptr;
      SERVERLOG("Thread %d (as player 2) exits from the game\r\n", tid);
   }

   rounds = 1;
   try_get_next_player();

   return {.is_rtcode = true, .rtcode = RTcode::EXIT};
}

void main() {
   my_tid = user::thread::get_tid();
   SERVERLOG("Starts\r\n");

   user::rpc::server().add_handler<RegisterToGame>(true);
   user::rpc::server().add_handler<ClientPlay>(true);
   user::rpc::server().add_handler<ClientExit>();

   // Get name server from initd and register itself
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client{ns_tid}.invoke<RegisterAs>(RpsServerName);

   // Initialize the RPS client pool
   RPSClient client_pool[MaxClientNum];
   for (int i = 0; i < MaxClientNum; ++i) {
      rps_client_freelist.push_back(client_pool + i);
   }

   while (true) user::rpc::server().listen_once();
}
