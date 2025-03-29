#pragma once

#include <user/rpc.h>
#include <user/syscalls.h>

#include <unordered_map>

#include <rpc_wrapper/interface.h>
#include <rpc_wrapper/packet_ring.h>

using rpc_wrapper::io::_::Config;

static constexpr auto TtlInterval = 5_ticks;

namespace io {

   extern std::unordered_map<tid_t, Config> configs;

   rpc_wrapper::io::TxPacket TxNotify();
   void RxNotify(rpc_wrapper::io::RxPacket);
   void TtlNotify();
   void server_main(Config config);
   void notifier_main(Config config);

} // namespace io
