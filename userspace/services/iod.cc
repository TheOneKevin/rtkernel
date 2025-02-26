#include <cxx/circular_fifo.h>
#include <cxx/linked_list.h>
#include <user/rpc.h>

#include "services/interface.h"

using namespace user;

//===----------------------------------------------------------------------===//

struct TidContainer : cxx::IntrusiveListNode<TidContainer> {
   tid_t id;
   char data;
   TidContainer(tid_t id, char data) : id{id}, data{data} {}
};

struct IodNotifier {
   /// @brief Notifier's config
   IodConfig config;
   /// @brief The notifier's TID
   tid_t owner = tid_t::INVALID;
   /// @brief Is the notifier blocked waiting for TX data? Requires `config.is_tx`
   bool tx_waiting = false;
   /// @brief List of blocked threads waiting for notifier (RX and TX)
   cxx::IntrusiveList<TidContainer> blocked{};
   /// @brief Circular FIFO for both RX and TX
   cxx::CircularFifo<256, char> buffer{};
};

// Counter for the number of children started so far, to disambiguate
// the configurations we will send them.
static size_t num_children = 0;
static IodNotifier configs[] = {
      IodNotifier{.config{.is_tx = false, .ch = 0}},
      IodNotifier{.config{.is_tx = true, .ch = 0}},
      IodNotifier{.config{.is_tx = false, .ch = 3}},
      IodNotifier{.config{.is_tx = true, .ch = 3}},
};
constexpr auto TotalNumConfigs = sizeof(configs) / sizeof(configs[0]);
static user::rpc::server server{};

static IodNotifier& find_child(bool is_tx, int ch) {
   for (size_t i = 0; i < TotalNumConfigs; i++) {
      if (configs[i].config.is_tx == is_tx && configs[i].config.ch == ch) {
         return configs[i];
      }
   }
   return configs[0];
}

static IodNotifier& find_child(tid_t owner) {
   for (size_t i = 0; i < TotalNumConfigs; i++) {
      if (configs[i].owner == owner) {
         return configs[i];
      }
   }
   return configs[0];
}

//===----------------------------------------------------------------------===//

IodConfig GetIodConfig() {
   if (num_children < 4) {
      configs[num_children].owner = server.sender_tid();
      return configs[num_children].config;
   }
   return IodConfig{.ch = -1};
}

char IodNotify(char c) {
   auto& notifier = find_child(server.sender_tid());
   if (notifier.config.is_tx) {
      assert(!notifier.tx_waiting);
      if (!notifier.buffer.empty()) {
         // There is buffered data to send
         const char data = notifier.buffer.pop();
         rpc::defer_reply<char>(notifier.owner, (char)data);
      } else if (notifier.blocked.empty()) {
         // Defer reply to notifier if no one is waiting and there's no data
         notifier.tx_waiting = true;
      } else {
         // Otherwise, grab the thread's data and output it
         auto thread = notifier.blocked.pop_back();
         const auto id = thread->id;
         const char data = thread->data;
         delete thread;
         rpc::defer_reply<char>(notifier.owner, (char)data);
         rpc::defer_reply<int>(id, 0);
      }
   } else {
      // Drop RX packets if the buffer is full
      notifier.buffer.push(c);
      // Is there anyone waiting for us?
      while (!notifier.blocked.empty()) {
         auto thread = notifier.blocked.pop_back();
         const auto id = thread->id;
         delete thread;
         rpc::defer_reply<int>(id, (int)notifier.buffer.pop());
      }
      // Let notifier know we're done here
      rpc::defer_reply<char>(notifier.owner, 0);
   }
   return 0;
}

int Getc(int ch) {
   // Invalid channel
   if (ch != 0 && ch != 3) {
      rpc::defer_reply<int>(server.sender_tid(), -1);
      return 0;
   }
   // Drain the notifier queue if possible. Otherwise, defer and await.
   auto& notifier = find_child(false, ch);
   if (!notifier.buffer.empty()) {
      auto c = notifier.buffer.pop();
      rpc::defer_reply<int>(server.sender_tid(), (int)c);
   } else {
      notifier.blocked.push_back(new TidContainer(server.sender_tid(), 0));
   }
   return 0;
}

int Putc(int ch, char c) {
   // Invalid channel
   if (ch != 0 && ch != 3) {
      rpc::defer_reply<int>(server.sender_tid(), 0);
      return 0;
   }
   // Grab the notifier and check if it's waiting for TX data
   // 1. If notifier IS waiting, reply to the notifier with the data.
   //    No queues are needed here.
   // 2. Otherwise, enqueue into the buffer, if it's not full.
   // 3. Finally, the notifier is NOT waiting + buffer full, then block the thread.
   auto& notifier = find_child(true, ch);
   if (notifier.tx_waiting) {
      notifier.tx_waiting = false;
      rpc::defer_reply<char>(notifier.owner, (char)c);
      rpc::defer_reply<int>(server.sender_tid(), 0);
   } else if (!notifier.buffer.full()) {
      notifier.buffer.push(c);
      rpc::defer_reply<int>(server.sender_tid(), 0);
   } else {
      notifier.blocked.push_back(new TidContainer(server.sender_tid(), c));
   }
   return 0;
}

//===----------------------------------------------------------------------===//

void main() {
   // 1. Let the notifier grab their configurations
   server.add_handler<GetIodConfig>();
   server.add_handler<IodNotify>(true);
   for (num_children = 0; num_children < TotalNumConfigs; num_children++) {
      auto id = thread::create(1, "bin/system/ionotifyd");
      assert(id != tid_t::INVALID, "Failed to create notifier");
      server.listen_once();
   }

   // 2. Register the public request API (before NS registration)
   server.add_handler<Getc>(true);
   server.add_handler<Putc>(true);

   // 3. Ask the init thread for the name server's ID, then register self
   auto id = rpc::client{thread::get_parent_tid()}.invoke<GetNameServerTid>();
   rpc::client{id}.invoke<RegisterAs>(TaskName{"iod"});

   // 4. Listen forever
   while (true) server.listen_once();
}
