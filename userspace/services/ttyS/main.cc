#include <user/rpc.h>
#include <cassert>

#include <unordered_map>

#include "common.h"
#include "user/thread.h"

using namespace io;
using namespace user;
using namespace rpc_wrapper::io;

std::unordered_map<tid_t, Config> io::configs;

static void add_config(tid_t id, Config config, Config::Type type) {
   assert(id != tid_t::INVALID);
   config.type = type;
   configs[id] = config;
   user::log("Registerd I/O channel %d type %d\r\n", (int)config.channel, (int)config.type);
}

Config rpc_wrapper::io::_::GetConfig() {
   // Return the config that we stored for this service
   return configs[rpc::server().sender_tid()];
}

void main() {
   const auto config = rpc::client{thread::get_parent_tid()}.invoke<_::GetConfig>();
   if (config.type == Config::Type::Master) {
      rpc::server().add_handler<_::GetConfig>();
      // Spawn the Rx notifier
      const auto rx_id = thread::create(config.rx_prio, thread::current_name());
      add_config(rx_id, config, Config::Type::RxNotifier);
      // Spawn the Tx notifier
      const auto tx_id = thread::create(config.tx_prio, thread::current_name());
      add_config(tx_id, config, Config::Type::TxNotifier);
      // If we must spawn a TTL notifier, spawn it
      if (config.has_ttl) {
         const auto ttl_id = thread::create(config.ttl_prio, thread::current_name());
         add_config(ttl_id, config, Config::Type::TtlNotifier);
      }
      // Start the I/O master
      io::server_main(config);
   } else {
      // Start the notifier loop
      io::notifier_main(config);
   }
}
