#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <libkernel/stdio.h>
#include <user/name_server.h>
#include <user/thread.h>

#include "requests.h"

static int my_thread_id = -1;

#define CLIENT3LOG(fmt, ...) \
   libkernel::out("[RPS_Client3 (thread %d)] " fmt, my_thread_id, ##__VA_ARGS__)

static inline void check_send_ret(int send_ret, int tid) {
   if (send_ret == -1) {
      CLIENT3LOG("FATAL: Thread %d does not exist, exiting...\r\n", tid);
      user::thread::exit();
   } else if (send_ret == -2) {
      CLIENT3LOG("FATAL: Thread %d is not waiting for reply, exiting...\r\n");
      user::thread::exit();
   } else if (send_ret >= MAX_MESSAGE_LEN) {
      CLIENT3LOG("FATAL: Reply from Thread %d is too long, exiting...\r\n", tid);
      user::thread::exit();
   }
}

[[noreturn]] void rps_client3() {
   my_thread_id = user::thread::my_tid();
   CLIENT3LOG("Starts\r\n");

   int send_ret = 0;
   int server_tid = -1;
   char recv_message[MAX_MESSAGE_LEN];

   while (true) {
      server_tid = user::name_server::who_is("rps_server");
      if (server_tid >= 0) break;
      user::thread::yield();
   }

   // Sign up to the game
   send_ret = user::thread::send(server_tid, GAME_SIGNUP, cxx::strlen(GAME_SIGNUP) + 1,
                                 recv_message, MAX_MESSAGE_LEN);
   check_send_ret(send_ret, server_tid);

   CLIENT3LOG("Received from server: %s\r\n", recv_message);
   if (cxx::strcmp(recv_message, GAME_START) != 0) {
      CLIENT3LOG("FATAL: Server didn't start game properly, exiting...\r\n");
      user::thread::exit();
   }

   // Play the game for two rounds
   CLIENT3LOG("Play rock\r\n");
   send_ret = user::thread::send(server_tid, PLAY_ROCK, cxx::strlen(PLAY_ROCK) + 1, recv_message,
                                 MAX_MESSAGE_LEN);
   check_send_ret(send_ret, server_tid);
   CLIENT3LOG("Received from server: %s\r\n", recv_message);

   CLIENT3LOG("Play rock\r\n");
   send_ret = user::thread::send(server_tid, PLAY_ROCK, cxx::strlen(PLAY_ROCK) + 1, recv_message,
                                 MAX_MESSAGE_LEN);
   check_send_ret(send_ret, server_tid);
   CLIENT3LOG("Received from server: %s\r\n", recv_message);

   // Exit the game
   CLIENT3LOG("Exit the game\r\n");
   send_ret = user::thread::send(server_tid, GAME_EXIT, cxx::strlen(GAME_EXIT) + 1, recv_message,
                                 MAX_MESSAGE_LEN);
   check_send_ret(send_ret, server_tid);
   CLIENT3LOG("Received from server: %s\r\n", recv_message);

   if (cxx::strcmp(recv_message, GAME_EXIT_ACK) != 0) {
      CLIENT3LOG("Server didn't ack exit properly\r\n");
   }

   CLIENT3LOG("Exits\r\n");
   user::thread::exit();
}
