// IWYU pragma: private, include "services/interface.h"
#pragma once

#include <cxx/utility.h>
#include <user/rpc.h>

namespace rpc_wrapper::io::_ {

   struct PACKED Config {
      enum class Type : uint8_t {
         Invalid = 0,
         Master,
         TtlNotifier,
         RxNotifier,
         TxNotifier,
      };
      Type type : 8;
      uint8_t channel : 8;
      uint8_t master_prio : 8;
      uint8_t rx_prio : 8;
      uint8_t tx_prio : 8;
      uint8_t ttl_prio : 8;
      uint8_t has_ttl : 1;
      uint64_t reserved : 15;
   };
   static_assert(sizeof(Config) == 8);

   static constexpr size_t RxPacketSize = 256;
   static constexpr size_t TxPacketSize = 256;
   static constexpr size_t NumInflightPackets = 256;

} // namespace rpc_wrapper::io::_

namespace rpc_wrapper::io {

   using RxPacket = user::rpc::MessageBuffer<_::RxPacketSize>;
   using TxPacket = user::rpc::MessageBuffer<_::TxPacketSize>;

} // namespace rpc_wrapper::io

namespace rpc_wrapper::io::_ {

   Config GetConfig();
   TxPacket TxNotify();
   void RxNotify(char);
   void TtlNotify();

} // namespace rpc_wrapper::io::_
