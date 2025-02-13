#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <user/assert.h>
#include <user/name_server.h>
#include <user/print.h>
#include <user/thread.h>

#include "requests.h"

static int my_thread_id = -1;

#define SERVERLOG(fmt, ...) \
   user::print("[RPS_Server (thread %d)] " fmt, my_thread_id, ##__VA_ARGS__)

enum PlayState { WAITING, ROCK, PAPER, SCISSORS, QUITING };

struct RPSClient : public cxx::IntrusiveListNode<RPSClient> {
   int tid;
   PlayState state;
   RPSClient() : tid{-1}, state{WAITING} {}
   RPSClient(int tid) : tid{tid}, state{WAITING} {}
};

static RPSClient* player1 = nullptr;
static RPSClient* player2 = nullptr;
static cxx::IntrusiveList<RPSClient> rps_client_queue;
static cxx::IntrusiveList<RPSClient> rps_client_freelist;

static inline bool is_valid_play(const char* message) {
   return cxx::strcmp(message, PLAY_ROCK) == 0 || cxx::strcmp(message, PLAY_PAPER) == 0 ||
          cxx::strcmp(message, PLAY_SCISSORS) == 0;
}

static inline const char* play_state_to_string(PlayState state) {
   switch (state) {
      case ROCK:
         return "rock";
      case PAPER:
         return "paper";
      case SCISSORS:
         return "scissors";
      default:
         return "<unknown>";
   }
}

static inline void check_reply_ret(int reply_ret, int tid) {
   if (reply_ret == -1) {
      SERVERLOG("FATAL: Thread %d does not exist, exiting...\r\n", tid);
      user::thread::exit();
   } else if (reply_ret == -2) {
      SERVERLOG("FATAL: Thread %d is not waiting for reply, exiting...\r\n", tid);
      user::thread::exit();
   } else if (reply_ret >= MAX_MESSAGE_LEN) {
      SERVERLOG("WARN: Reply for thread %d is longer than MAX_MESSAGE_LEN\r\n", tid);
   }
}

static inline RPSClient* get_next_player(const char* player) {
   if (rps_client_queue.empty()) return nullptr;
   RPSClient* next_player = rps_client_queue.pop_front();
   SERVERLOG("Thread %d goes up as %s\r\n", next_player->tid, player);
   return next_player;
}

static void signup(int tid) {
   RPSClient* client = rps_client_freelist.pop_front();
   assert(client, "No more free RPSClient object");
   client->tid = tid;

   if (player1 && player2) {
      rps_client_queue.push_back(client);
      SERVERLOG("Thread %d sign up and is added to queue\r\n", tid);
      return;
   }

   if (!player1) {
      player1 = client;
      SERVERLOG("Thread %d sign up as Player 1\r\n", tid);
   } else {
      player2 = client;
      SERVERLOG("Thread %d sign up as Player 2\r\n", tid);
   }

   if (player1 && player2) {
      int reply_ret = 0;
      reply_ret = user::thread::reply(player1->tid, GAME_START, cxx::strlen(GAME_START) + 1);
      check_reply_ret(reply_ret, player1->tid);
      reply_ret = user::thread::reply(player2->tid, GAME_START, cxx::strlen(GAME_START) + 1);
      check_reply_ret(reply_ret, player2->tid);

      SERVERLOG("Game starts. Player 1: thread %d, Player 2: thread %d\r\n", player1->tid,
                player2->tid);
   }
}

static void play_game(const char* message, int tid) {
   assert(player1, "Player 1 is null when the game is started");
   assert(player2, "Player 2 is null when the game is started");

   PlayState* change_state = (player1->tid == tid) ? &(player1->state) : &(player2->state);

   if (cxx::strcmp(message, PLAY_ROCK) == 0) {
      *change_state = ROCK;
   } else if (cxx::strcmp(message, PLAY_PAPER) == 0) {
      *change_state = PAPER;
   } else if (cxx::strcmp(message, PLAY_SCISSORS) == 0) {
      *change_state = SCISSORS;
   } else {
      SERVERLOG("Unknown play, skipped\r\n");
      return;
   }

   // If both players have played, calculate the result
   if (player1->state != WAITING && player2->state != WAITING) {
      char p1_result[16];
      char p2_result[16];
      char server_result[16];

      if (player1->state == player2->state) {
         cxx::strcpy(p1_result, "Tie");
         cxx::strcpy(p2_result, "Tie");
         cxx::strcpy(server_result, "Tie");
      } else if ((player1->state == ROCK && player2->state == SCISSORS) ||
                 (player1->state == PAPER && player2->state == ROCK) ||
                 (player1->state == SCISSORS && player2->state == PAPER)) {
         cxx::strcpy(p1_result, "You win");
         cxx::strcpy(p2_result, "You lose");
         cxx::strcpy(server_result, "Player 1 wins");
      } else {
         cxx::strcpy(p1_result, "You lose");
         cxx::strcpy(p2_result, "You win");
         cxx::strcpy(server_result, "Player 2 wins");
      }

      int reply_ret = 0;
      char p1_message[MAX_MESSAGE_LEN];
      char p2_message[MAX_MESSAGE_LEN];

      cxx::strcpy(p1_message, "Your opponent plays ");
      cxx::strcat(p1_message, play_state_to_string(player2->state));
      cxx::strcat(p1_message, ". ");
      cxx::strcat(p1_message, p1_result);

      cxx::strcpy(p2_message, "Your opponent plays ");
      cxx::strcat(p2_message, play_state_to_string(player1->state));
      cxx::strcat(p2_message, ". ");
      cxx::strcat(p2_message, p2_result);

      reply_ret = user::thread::reply(player1->tid, p1_message, cxx::strlen(p1_message) + 1);
      check_reply_ret(reply_ret, player1->tid);
      reply_ret = user::thread::reply(player2->tid, p2_message, cxx::strlen(p2_message) + 1);
      check_reply_ret(reply_ret, player2->tid);

      SERVERLOG("Player 1 plays %s. Player 2 plays %s. %s\r\n",
                play_state_to_string(player1->state), play_state_to_string(player2->state),
                server_result);

      // Reset the state of the players for the next round
      player1->state = WAITING;
      player2->state = WAITING;
   }
}

static void client_exit(int tid) {
   int reply_ret = 0;
   bool is_player1 = (player1 && player1->tid == tid);
   bool is_player2 = (player2 && player2->tid == tid);

   if (!is_player1 && !is_player2) {
      RPSClient* leave_client = nullptr;
      for (auto* client : rps_client_queue) {
         if (client->tid == tid) leave_client = client;
      }
      rps_client_queue.remove(leave_client);
      rps_client_freelist.push_back(leave_client);

   } else if (is_player1) {
      reply_ret = user::thread::reply(player1->tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
      check_reply_ret(reply_ret, player1->tid);

      rps_client_freelist.push_back(player1);
      SERVERLOG("Thread %d (as player 1) exits from the game\r\n", tid);
      player2->state = QUITING;
      player1 = get_next_player("player 1");

   } else if (is_player2) {
      reply_ret = user::thread::reply(player2->tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
      check_reply_ret(reply_ret, player2->tid);

      rps_client_freelist.push_back(player2);
      SERVERLOG("Thread %d (as player 2) exits from the game\r\n", tid);
      player1->state = QUITING;
      player2 = get_next_player("player 2");
   }
}

void main() {
   my_thread_id = user::thread::my_tid();
   SERVERLOG("RPS Server started\r\n");

   // Register the server in the name server
   // user::name_server::register_as("rps_server");
   // SERVERLOG("RPS Server registered in the name server\r\n");

   RPSClient client_pool[10];
   for (int i = 0; i < 10; ++i) {
      rps_client_freelist.push_back(client_pool + i);
   }

   int sender_tid = 0;
   int recv_ret = 0;
   char message[MAX_MESSAGE_LEN];

   while (true) {
      // Receive messages from clients
      recv_ret = user::thread::receive(&sender_tid, message, MAX_MESSAGE_LEN);
      if (recv_ret >= MAX_MESSAGE_LEN) {
         int extra_bytes = recv_ret - MAX_MESSAGE_LEN + 1;
         SERVERLOG("Received message is %d bytes longer than the max length, skipped\r\n",
                   extra_bytes);
         continue;
      }
      SERVERLOG("Received message from thread %d: %s\r\n", sender_tid, message);

      // Check if we need to notify any player to quit
      if (player1 && player1->state == QUITING && sender_tid == player1->tid) {
         int reply_ret =
               user::thread::reply(player1->tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
         check_reply_ret(reply_ret, sender_tid);
         SERVERLOG("Thread %d (as player 1) exits from the game\r\n", player1->tid);
         rps_client_freelist.push_back(player1);
         player1 = get_next_player("player 1");
         continue;
      } else if (player2 && player2->state == QUITING && sender_tid == player2->tid) {
         int reply_ret =
               user::thread::reply(player2->tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
         check_reply_ret(reply_ret, sender_tid);
         SERVERLOG("Thread %d (as player 2) exits from the game\r\n", player2->tid);
         rps_client_freelist.push_back(player2);
         player2 = get_next_player("player 2");
         continue;
      }

      // Handle the request
      if (cxx::strcmp(message, GAME_SIGNUP) == 0) {
         signup(sender_tid);

      } else if (cxx::strcmp(message, GAME_EXIT) == 0) {
         client_exit(sender_tid);

      } else if (is_valid_play(message)) {
         if (player1 && player2)
            play_game(message, sender_tid);
         else
            SERVERLOG("Game is not started yet, skipped\r\n");

      } else {
         SERVERLOG("Unknown request, skipped\r\n");
      }
   }
}
