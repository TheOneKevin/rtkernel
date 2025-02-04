#include <cxx/linked_list.h>
#include <cxx/new.h>
#include <cxx/string.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>
#include <user/name_server.h>
#include <user/thread.h>

#include "core/slab.h"
#include "requests.h"

#define SERVERLOG(fmt, ...) libkernel::out("[RPS_Server] " fmt, ##__VA_ARGS__)

enum PlayState {
   WAITING,
   ROCK,
   PAPER,
   SCISSORS,
};

struct RPSClient : public cxx::IntrusiveListNode<RPSClient> {
   int tid;
   PlayState state;
   RPSClient(int tid) : tid(tid), state(WAITING) {}
};

static cxx::IntrusiveList<RPSClient> rps_client_queue;
static bool game_start = false;

static inline RPSClient* player1() {
   if (rps_client_queue.empty()) {
      return nullptr;
   }
   return rps_client_queue.first();
}

static inline RPSClient* player2() {
   if (rps_client_queue.size() < 2) {
      return nullptr;
   }
   return *(++rps_client_queue.begin());
}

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
      SERVERLOG("FATAL: Thread %d is not waiting for reply, exiting...\r\n");
      user::thread::exit();
   } else if (reply_ret >= MAX_MESSAGE_LEN) {
      SERVERLOG("WARN: Reply for Thread %d is longer than MAX_MESSAGE_LEN\r\n", tid);
   }
}

static void signup(int tid) {
   auto buf = core::slab::alloc<RPSClient>();
   assert(buf, "Failed to allocate buffer for signup()");
   auto client = new (buf.unwrap()) RPSClient(tid);
   rps_client_queue.push_back(client);
   SERVERLOG("Thread %d sign up and is added to queue\r\n", tid);
}

static void check_and_start_game() {
   // If the game is already started, don't need to reply clients again
   if (game_start) return;

   // Check if there are two players in the queue. If so, start the game
   RPSClient* p1 = player1();
   RPSClient* p2 = player2();
   if (!p1 || !p2) return;

   int reply_ret = 0;
   reply_ret = user::thread::reply(p1->tid, GAME_START, cxx::strlen(GAME_START) + 1);
   check_reply_ret(reply_ret, p1->tid);
   reply_ret = user::thread::reply(p2->tid, GAME_START, cxx::strlen(GAME_START) + 1);
   check_reply_ret(reply_ret, p2->tid);
   game_start = true;

   SERVERLOG("Game starts. Player 1: Thread %d, Player 2: Thread %d\r\n", p1->tid, p2->tid);
}

static void play_game(const char* message, int tid) {
   RPSClient* p1 = player1();
   RPSClient* p2 = player2();
   assert(p1, "Player 1 is null when the game is started");
   assert(p2, "Player 2 is null when the game is started");

   PlayState* change_state = (p1->tid == tid) ? &(p1->state) : &(p2->state);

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
   if (p1->state != WAITING && p2->state != WAITING) {
      char p1_result[16];
      char p2_result[16];
      char server_result[16];

      if (p1->state == p2->state) {
         cxx::strcpy(p1_result, "Tie");
         cxx::strcpy(p2_result, "Tie");
         cxx::strcpy(server_result, "Tie");
      } else if ((p1->state == ROCK && p2->state == SCISSORS) ||
                 (p1->state == PAPER && p2->state == ROCK) ||
                 (p1->state == SCISSORS && p2->state == PAPER)) {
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

      libkernel::sprintf(
            p1_message, "Your opponent plays %s, %s", play_state_to_string(p2->state), p2_result);
      libkernel::sprintf(
            p2_message, "Your opponent plays %s, %s", play_state_to_string(p1->state), p1_result);

      reply_ret = user::thread::reply(p1->tid, p1_message, cxx::strlen(p1_message) + 1);
      check_reply_ret(reply_ret, p1->tid);
      reply_ret = user::thread::reply(p2->tid, p2_message, cxx::strlen(p2_message) + 1);
      check_reply_ret(reply_ret, p2->tid);

      SERVERLOG("Player 1 plays %s. Player 2 plays %s. %s\r\n",
                play_state_to_string(p1->state),
                play_state_to_string(p2->state),
                server_result);

      // Reset the state of the players for the next round
      p1->state = WAITING;
      p2->state = WAITING;
   }
}

static void exit(int tid) {
   int idx = 0;
   int reply_ret = 0;
   RPSClient* leave_client = nullptr;

   for (auto client : rps_client_queue) {
      if (client->tid == tid) {
         leave_client = client;
         break;
      }
      idx++;
   }

   if (idx >= 2) {
      rps_client_queue.remove(leave_client);
      // FIXME(frank): Free the exit client when the slab allocator is implemented
      (void)leave_client;

      reply_ret = user::thread::reply(tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
      check_reply_ret(reply_ret, tid);
      SERVERLOG("Thread %d exits from the queue while waiting\r\n", tid);

   } else if (!game_start) {
      rps_client_queue.remove(leave_client);
      // FIXME(frank): Free the exit client when the slab allocator is implemented
      (void)leave_client;

      reply_ret = user::thread::reply(tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
      check_reply_ret(reply_ret, tid);
      SERVERLOG("Thread %d (as Player %d) exits while waiting for the opponent\r\n", tid, idx + 1);

   } else {
      RPSClient* p1 = player1();
      RPSClient* p2 = player2();

      rps_client_queue.remove(p1);
      rps_client_queue.remove(p2);
      // FIXME(frank): Free the exit client when the slab allocator is implemented
      (void)p1;
      (void)p2;

      if (tid == p1->tid) {
         reply_ret = user::thread::reply(p1->tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
         check_reply_ret(reply_ret, p1->tid);
         reply_ret =
               user::thread::reply(p2->tid, GAME_OTHER_EXIT, cxx::strlen(GAME_OTHER_EXIT) + 1);
         check_reply_ret(reply_ret, p2->tid);
      } else {
         reply_ret =
               user::thread::reply(p1->tid, GAME_OTHER_EXIT, cxx::strlen(GAME_OTHER_EXIT) + 1);
         check_reply_ret(reply_ret, p1->tid);
         reply_ret = user::thread::reply(p2->tid, GAME_EXIT_ACK, cxx::strlen(GAME_EXIT_ACK) + 1);
         check_reply_ret(reply_ret, p2->tid);
      }
      SERVERLOG("Thread %d (as Player %d) exits from the game\r\n", tid, idx + 1);
      game_start = false;
   }
}

[[noreturn]] void rps_server() {
   SERVERLOG("RPS Server started\r\n");

   // Register the server in the name server
   user::name_server::register_as("rps_server");
   SERVERLOG("RPS Server registered in the name server\r\n");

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

      // Handle the request
      if (cxx::strcmp(message, GAME_SIGNUP) == 0) {
         signup(sender_tid);
         check_and_start_game();

      } else if (cxx::strcmp(message, GAME_EXIT) == 0) {
         exit(sender_tid);

      } else if (is_valid_play(message)) {
         if (game_start)
            play_game(message, sender_tid);
         else
            SERVERLOG("Game is not started yet, skipped\r\n");

      } else {
         SERVERLOG("Unknown request, skipped\r\n");
      }
   }

   SERVERLOG("No one is waiting for game, exiting...\r\n");
   user::thread::exit();
}
