// #include <cxx/hash_map.h>
// #include <cxx/new.h>
// #include <cxx/string.h>
// #include <libkernel/assert.h>
// #include <libkernel/stdio.h>
// #include <user/name_server.h>
// #include <user/thread.h>

// #include "core/slab.h"
// #include "core/thread.h"

// #define NAME_SERVER_LOG(fmt, ...) libkernel::out("[NameServer] " fmt, ##__VA_ARGS__)

// constexpr static const char* CMD_REGISTER = "register:";
// constexpr static const char* CMD_WHOIS = "whois:";
// constexpr static const char* CMD_REPLY = "reply:";
// constexpr static const char* CMD_ERROR = "error";

// constexpr static int MAX_NAME_LEN = core::thread::Thread::MAX_NAME_LEN;
// constexpr static int MAX_CMD_LEN = MAX_NAME_LEN + 10;

// static int server_tid = -1;

// using HashMap = cxx::HashMap<const char*, int, MAX_NAME_LEN>;
// using HashNode = cxx::HashMapNode<const char*, int, MAX_NAME_LEN>;

// [[noreturn]] void name_server_thread();

// static inline int check_send_ret(int send_ret) {
//    if (send_ret == -1) {
//       libkernel::out("Cannot reach the name server\r\n");
//       return -1;

//    } else if (send_ret == -2) {
//       libkernel::out("SRR transaction could not be completed\r\n");
//       return -1;

//    } else if (send_ret >= MAX_CMD_LEN) {
//       libkernel::out("Name server's reply is too long\r\n");
//       return -1;
//    }

//    return 0;
// }

// void user::name_server::start() {
//    if (server_tid != -1) {
//       libkernel::out("Name server already started\r\n");
//       return;
//    }

//    server_tid = user::thread::create(0, name_server_thread);
//    libkernel::out("Name server (Thread %d) created with priority 0\r\n", server_tid);
// }

// int user::name_server::register_as(const char* name) {
//    if (server_tid == -1) {
//       libkernel::out("Name server not started yet\r\n");
//       return -1;
//    }

//    char send_msg[MAX_CMD_LEN];
//    char recv_msg[MAX_CMD_LEN];
//    libkernel::sprintf(send_msg, "%s%s", CMD_REGISTER, name);

//    int send_ret =
//          user::thread::send(server_tid, send_msg, cxx::strlen(send_msg) + 1, recv_msg, MAX_CMD_LEN);

//    int check = check_send_ret(send_ret);
//    if (check != 0) return check;

//    if (cxx::strcmp(recv_msg, CMD_ERROR) == 0) {
//       libkernel::out("Name server failed to process the cmd\r\n", recv_msg);
//       return -1;

//    } else if (!cxx::str_startswith(recv_msg, CMD_REPLY)) {
//       libkernel::out("Name server's reply is invalid\r\n", recv_msg);
//       return -1;
//    }

//    libkernel::out("%s registered successfully\r\n", name);
//    return 0;
// }

// int user::name_server::who_is(const char* name) {
//    if (server_tid == -1) {
//       libkernel::out("Name server not started yet\r\n");
//       return -1;
//    }

//    char send_msg[MAX_CMD_LEN];
//    char recv_msg[MAX_CMD_LEN];
//    libkernel::sprintf(send_msg, "%s%s", CMD_WHOIS, name);

//    int send_ret =
//          user::thread::send(server_tid, send_msg, cxx::strlen(send_msg) + 1, recv_msg, MAX_CMD_LEN);

//    int check = check_send_ret(send_ret);
//    if (check != 0) return check;

//    if (cxx::strcmp(recv_msg, CMD_ERROR) == 0) {
//       libkernel::out("Name server failed to process the cmd\r\n", recv_msg);
//       return -1;

//    } else if (!cxx::str_startswith(recv_msg, CMD_REPLY)) {
//       libkernel::out("Name server's reply is invalid\r\n", recv_msg);
//       return -1;
//    }

//    return cxx::atoi(recv_msg + cxx::strlen(CMD_WHOIS));
// }

// static void free_hash_node(HashNode* node) { core::slab::free(node); }

// void name_server_thread() {
//    HashMap name_to_tid(free_hash_node);
//    char recv_msg[MAX_CMD_LEN];
//    int sender_tid = -1;

//    while (true) {
//       int recv_ret = user::thread::receive(&sender_tid, recv_msg, MAX_CMD_LEN);
//       if (recv_ret >= MAX_CMD_LEN) {
//          int extra_bytes = recv_ret - MAX_CMD_LEN + 1;
//          NAME_SERVER_LOG("Received cmd is %d bytes longer than the max length, skipped\r\n",
//                          extra_bytes);
//          continue;
//       }

//       NAME_SERVER_LOG("Received cmd from thread %d: %s\r\n", sender_tid, recv_msg);

//       if (cxx::str_startswith(recv_msg, CMD_REGISTER)) {
//          const char* name = recv_msg + cxx::strlen(CMD_REGISTER);
//          HashNode* node = name_to_tid.find(name);

//          if (node) {
//             NAME_SERVER_LOG("Name %s already registered, overwriting\r\n", name);
//             node->value = sender_tid;

//          } else {
//             auto buf = core::slab::alloc<HashNode>();
//             assert(buf, "Failed to allocate buffer for NameServer entry");
//             node = new (buf.unwrap()) HashNode(name, sender_tid);
//             name_to_tid.insert(node);
//          }

//          user::thread::reply(sender_tid, CMD_REPLY, cxx::strlen(CMD_REPLY) + 1);

//       } else if (cxx::str_startswith(recv_msg, CMD_WHOIS)) {
//          const char* name = recv_msg + cxx::strlen(CMD_WHOIS);
//          HashNode* node = name_to_tid.find(name);
//          char reply_msg[MAX_CMD_LEN];
//          char* reply_ptr = reply_msg;

//          cxx::strncpy(reply_ptr, CMD_REPLY, cxx::strlen(CMD_REPLY));
//          reply_ptr += cxx::strlen(CMD_REPLY);

//          if (node) {
//             cxx::itoa(node->value, reply_ptr);
//          } else {
//             cxx::strcpy(reply_ptr, "-2");
//          }

//          user::thread::reply(sender_tid, reply_msg, cxx::strlen(reply_msg) + 1);

//       } else {
//          NAME_SERVER_LOG("Name server received an invalid cmd\r\n");
//          continue;
//       }
//    }
// }
