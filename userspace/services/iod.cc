#include <cxx/circular_fifo.h>
#include <cxx/linked_list.h>
#include <user/rpc.h>

#include "services/interface.h"
#include "user/syscalls.h"

using namespace user;

//===----------------------------------------------------------------------===//

struct TidContainer : cxx::IntrusiveListNode<TidContainer> {
   tid_t id;
   char data;
   int ttl;
   TidContainer(tid_t id, char data, int ttl = 0) : id{id}, data{data}, ttl{ttl} {}
};

struct IodNotifier {
   /// @brief Notifier's config
   IodConfig config;
   /// @brief The notifier's TID
   tid_t owner = tid_t::INVALID;
   /// @brief Have we blocked the notifier?
   bool is_blocked = false;
   /// @brief List of blocked threads waiting for notifier (RX and TX)
   cxx::IntrusiveList<TidContainer> blocked{};
   /// @brief Circular FIFO for both RX and TX
   cxx::CircularFifo<256, char> buffer{};
};

// Counter for the number of children started so far, to disambiguate
// the configurations we will send them.
static size_t num_children = 0;
using IodType = IodConfig::Type;
static IodNotifier configs[] = {
      IodNotifier{.config{.type = IodType::Rx, .ch = 0}},
      IodNotifier{.config{.type = IodType::Tx, .ch = 0}},
      IodNotifier{.config{.type = IodType::Rx, .ch = 3}},
      IodNotifier{.config{.type = IodType::Tx, .ch = 3}},
      IodNotifier{.config{.type = IodType::TtlNotifier, .clockd = tid_t::INVALID}},
};
constexpr auto TotalNumConfigs = sizeof(configs) / sizeof(configs[0]);
static user::rpc::server server{};
static user::rpc::client clockd{tid_t::INVALID};

static IodNotifier& find_child(IodType ty, int ch) {
   for (size_t i = 0; i < TotalNumConfigs; i++) {
      if (configs[i].config.type == ty && configs[i].config.ch == ch) {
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
   if (num_children < TotalNumConfigs) {
      configs[num_children].owner = server.sender_tid();
      if (configs[num_children].config.type == IodType::TtlNotifier)
         configs[num_children].config.clockd = clockd.get_tid();
      return configs[num_children].config;
   }
   return IodConfig{};
}

char IodNotify(char c) {
   auto& notifier = find_child(server.sender_tid());
   switch (notifier.config.type) {
      case IodType::Tx: {
         assert(!notifier.is_blocked);
         if (!notifier.buffer.empty()) {
            // There is buffered data to send
            const char data = notifier.buffer.pop();
            rpc::defer_reply<char>(notifier.owner, (char)data);
         } else if (notifier.blocked.empty()) {
            // Defer reply to notifier if no one is waiting and there's no data
            notifier.is_blocked = true;
         } else {
            // Otherwise, grab the thread's data and output it
            auto thread = notifier.blocked.pop_back();
            const auto id = thread->id;
            const char data = thread->data;
            delete thread;
            rpc::defer_reply<char>(notifier.owner, (char)data);
            rpc::defer_reply<int>(id, 0);
         }
         break;
      }
      case IodType::Rx: {
         // Drop RX packets if the buffer is full
         notifier.buffer.push(c);
         // Is there anyone waiting for us? Drain as much of the buffer as we can
         while (!notifier.blocked.empty() && !notifier.buffer.empty()) {
            auto thread = notifier.blocked.pop_back();
            const auto id = thread->id;
            delete thread;
            rpc::defer_reply<int>(id, (int)notifier.buffer.pop());
         }
         // Is the buffer full? If it is full, then don't let the notifier
         // spam us anymore. Otherwise, let notifier know we're done here.
         if (notifier.buffer.full()) {
            notifier.is_blocked = true;
         } else {
            rpc::defer_reply<char>(notifier.owner, 0);
         }
         break;
      }
      case IodType::TtlNotifier: {
         auto time = clockd.invoke<Time>();
         for (size_t i = 0; i < TotalNumConfigs; i++) {
            if (configs[i].config.type != IodType::Rx) continue;
            cxx::IntrusiveList<TidContainer> tmp;
            while (!configs[i].blocked.empty()) {
               auto t = configs[i].blocked.pop_back();
               if (time >= t->ttl && t->ttl > 0) {
                  rpc::defer_reply<int>(t->id, -1);
               } else {
                  tmp.push_back(t);
               }
            }
            while (!tmp.empty()) configs[i].blocked.push_back(tmp.pop_back());
         }
         rpc::defer_reply<char>(notifier.owner, 0);
         break;
      }
   }
   return 0;
}

int Getc(int ch) { return GetcTimeout(ch, -1); }

int GetcTimeout(int ch, int timeout) {
   // Invalid channel
   if (ch != 0 && ch != 3) {
      rpc::defer_reply<int>(server.sender_tid(), -1);
      return 0;
   }
   // Drain the notifier queue if possible
   // 1. If the notifier buffer is not empty, then reply to the caller and
   //    drain the buffer by 1 character.
   // 2. Otherwise, we're out of characters. So, block the caller.
   auto& notifier = find_child(IodType::Rx, ch);
   if (!notifier.buffer.empty()) {
      auto c = notifier.buffer.pop();
      rpc::defer_reply<int>(server.sender_tid(), (int)c);
   } else {
      uint32_t ttl = 0;
      if (timeout > 0) {
         ttl = clockd.invoke<Time>() + timeout;
      }
      notifier.blocked.push_back(new TidContainer(server.sender_tid(), 0, ttl));
   }
   // Unblock the notifier if there is buffer space
   if (!notifier.buffer.full() && notifier.is_blocked) {
      notifier.is_blocked = false;
      rpc::defer_reply<char>(notifier.owner, 0);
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
   auto& notifier = find_child(IodType::Tx, ch);
   if (notifier.is_blocked) {
      notifier.is_blocked = false;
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
   // 1. Grab the clock server
   auto id = rpc::client{thread::get_parent_tid()}.invoke<GetNameServerTid>();
   rpc::client nsd{id};
   auto clock_id = tid_t::INVALID;
   while (clock_id == tid_t::INVALID) clock_id = nsd.invoke<WhoIs>(TaskName{"clockd"});
   clockd.set_tid(clock_id);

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
   server.add_handler<GetcTimeout>(true);

   // 3. Ask the init thread for the name server's ID, then register self
   nsd.invoke<RegisterAs>(TaskName{"iod"});

   // 4. Listen forever
   while (true) server.listen_once();
}
