#include <cxx/circular_fifo.h>
#include <sys/types.h>
#include <user/rpc.h>
#include <user/services.h>

#include <cassert>
#include <vector>

#include "common.h"
#include "core/constants.h"

using namespace user;
using namespace rpc_wrapper::io;

//===----------------------------------------------------------------------===//
// Notifier state tracking and whatnot
//===----------------------------------------------------------------------===//

struct TidContainer final {
   tid_t id;
   std::optional<TxPacket> data;
   us_t ttl;
   TidContainer(tid_t id, TxPacket&& data)
         : id{id}, data{std::forward<TxPacket>(data)}, ttl{0_us} {}
   TidContainer(tid_t id, us_t ttl) : id{id}, data{std::nullopt}, ttl{ttl} {}
};

struct NotifierState final {
   /// @brief The notifier's TID
   tid_t owner;
   /// @brief Have we blocked the notifier?
   bool is_blocked;
   /// @brief List of blocked threads waiting for notifier
   std::vector<TidContainer> blocked;

   NotifierState() : owner{tid_t::INVALID}, is_blocked{false}, blocked{} {}
};

static auto local_time = 0_us;
static NotifierState tx_notifier{};
static NotifierState rx_notifier{};
static PacketRingBuffer<_::NumInflightPackets, _::TxPacketSize> tx_packets{};
static PacketRingBuffer<4, _::RxPacketSize> rx_packets{};
RxPacket dummy_packet{};

//===----------------------------------------------------------------------===//
// I/O Notification handler
//===----------------------------------------------------------------------===//

static void Defer_TxNotify() {
   auto& notifier = tx_notifier;
   notifier.is_blocked = false;
   if (!tx_packets.empty()) {
      // There is buffered data to send
      TxPacket pkt{tx_packets.peek()};
      rpc::defer_reply<io::TxNotify>(notifier.owner, std::move(pkt));
      tx_packets.pop();
   } else if (!notifier.blocked.empty()) {
      // The TX buffer is empty, but there are threads waiting to send.
      const auto id = notifier.blocked.back().id;
      TxPacket pkt{notifier.blocked.back().data.value()};
      rpc::defer_reply<io::TxNotify>(notifier.owner, std::move(pkt));
      notifier.blocked.pop_back();
      rpc::defer_reply<Write>(id);
   } else {
      // Both TX is empty, and there are no threads sending data.
      // So, block the notifier until a thread sends us data.
      notifier.is_blocked = true;
   }
}

static void Defer_RxNotify(RxPacket pkt) {
   auto& notifier = rx_notifier;
   notifier.is_blocked = false;
   // Drop RX packets if the buffer is full
   bool pkt_lost = false;
   if (pkt.size() > 0) {
      if (rx_packets.can_fit(pkt)) {
         rx_packets.push(pkt);
      } else {
         pkt_lost = true;
      }
   }
   // Is there anyone waiting for us? Drain as much of the buffer as we can
   while (!notifier.blocked.empty() && !rx_packets.empty()) {
      const auto id = notifier.blocked.back().id;
      TxPacket pkt{rx_packets.peek()};
      rpc::defer_reply<Read>(id, std::move(pkt));
      rx_packets.pop();
      notifier.blocked.pop_back();
   }
   // Is the buffer full? If it is full, then don't let the notifier
   // spam us anymore. Otherwise, let notifier know we're done here.
   if (pkt_lost && !rx_packets.can_fit(pkt)) {
      notifier.is_blocked = true;
   } else {
      rpc::defer_reply<io::RxNotify>(notifier.owner);
   }
}

void io::TtlNotify() {
   local_time += 5 * core::KernelTickInterval;
   // Erase all the threads that have died
   std::erase_if(rx_notifier.blocked, [](TidContainer& t) {
      const bool dead = local_time >= t.ttl && t.ttl > 0_us;
      if (dead) {
         dummy_packet.resize(0);
         rpc::defer_reply<Read>(t.id, dummy_packet);
      }
      return dead;
   });
}

//===----------------------------------------------------------------------===//
// Public server I/O handlers
//===----------------------------------------------------------------------===//

static void Defer_Read(int, int, us_t timeout) {
   auto& notifier = rx_notifier;
   // Drain the notifier queue if possible
   // 1. If the notifier buffer is not empty, then reply to the caller and
   //    drain the buffer by 1 character.
   // 2. Otherwise, we're out of characters. So, block the caller.
   if (!rx_packets.empty()) {
      RxPacket pkt{rx_packets.peek()};
      rpc::defer_reply<Read>(rpc::server().sender_tid(), std::move(pkt));
      rx_packets.pop();
   } else {
      auto ttl = 0_us;
      if (timeout > 0_us) {
         ttl = local_time + timeout;
      }
      notifier.blocked.emplace_back(rpc::server().sender_tid(), ttl);
   }
   // Unblock the notifier if there is buffer space
   if (!rx_packets.is_full() && notifier.is_blocked) {
      notifier.is_blocked = false;
      rpc::defer_reply<io::RxNotify>(notifier.owner);
   }
}

static void Defer_Write(TxPacket msg) {
   auto& notifier = tx_notifier;
   // 1. If notifier IS waiting, reply to the notifier with the data.
   //    No queues are needed here.
   // 2. Otherwise, enqueue into the buffer, if it's not full.
   // 3. Finally, the notifier is NOT waiting + buffer full, then block the thread.
   if (notifier.is_blocked) {
      notifier.is_blocked = false;
      rpc::defer_reply<io::TxNotify>(notifier.owner, std::move(msg));
      rpc::defer_reply<Write>(rpc::server().sender_tid());
   } else if (tx_packets.can_fit(msg)) {
      tx_packets.push(msg);
      rpc::defer_reply<Write>(rpc::server().sender_tid());
   } else {
      notifier.blocked.emplace_back(rpc::server().sender_tid(), std::move(msg));
   }
}

//===----------------------------------------------------------------------===//
// io::server_main
//===----------------------------------------------------------------------===//

void io::server_main(Config config) {
   using namespace rpc_wrapper::ns;
   for (auto& [key, value] : io::configs) {
      if (value.type == _::Config::Type::RxNotifier) {
         rx_notifier.owner = key;
      } else if (value.type == _::Config::Type::TxNotifier) {
         tx_notifier.owner = key;
      }
   }
   assert(rx_notifier.owner != tid_t::INVALID);
   assert(tx_notifier.owner != tid_t::INVALID);
   rpc::server().add_deferred<Read, Defer_Read>();
   rpc::server().add_deferred<Write, Defer_Write>();
   rpc::server().add_deferred<io::TxNotify, Defer_TxNotify>();
   rpc::server().add_deferred<io::RxNotify, Defer_RxNotify>();
   rpc::server().add_handler<io::TtlNotify>();
   if (config.channel == 0) {
      services::register_as("/dev/ttyS0");
   } else if (config.channel == 3) {
      services::register_as("/dev/ttyS3");
   } else {
      throw std::runtime_error{"Received invalid channel number"};
   }
   while (true) rpc::server().listen_once();
}
