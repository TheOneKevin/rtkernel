#include <user/rpc.h>

#include <charconv>
#include <cstdio>
#include <optional>
#include <stdexcept>

#include "rpc_wrapper/interface.h"
#include "rpc_wrapper/packet_ring.h"
#include "user/rpc.h"
#include "user/services.h"
#include "user/syscalls.h"
#include "user/thread.h"

using namespace user;
using rpc_wrapper::io::RxPacket;
using rpc_wrapper::io::TxPacket;
constexpr int NumInflightPackets = rpc_wrapper::io::_::NumInflightPackets;

static PacketRingBuffer<NumInflightPackets, RxPacket::TotalBufSize> tx_buf_;
static PacketRingBuffer<NumInflightPackets, RxPacket::TotalBufSize> rx_buf_;
static tid_t slave_waiting_ = tid_t::INVALID;
static std::optional<TxPacket> slave_packet_ = std::nullopt;
RxPacket empty_rx_packet{};

//===----------------------------------------------------------------------===//
// PTM Controller
//===----------------------------------------------------------------------===//

static int pts_counter = 1;
static int pts_priority = 0;

rpc_wrapper::ns::Task rpc_wrapper::pts::Open() {
   auto cur_pts = pts_counter++;
   thread::args args{};
   // Put the /dev/pts/N as the first argument
   TaskName path{};
   std::sprintf(path.name, "/dev/pts/%u", cur_pts);
   args.putarg(path.name);
   // Dummy argument
   args.putarg("0");
   auto pts = thread::create(pts_priority, thread::current_name(), args);
   return rpc_wrapper::ns::Task{
         .id = pts, .channel = cur_pts /** Channel N is the master */
   };
}

void ptmx_main() {
   rpc::server().add_handler<rpc_wrapper::pts::Open>();
   services::register_as("/dev/ptmx");
   while (true) rpc::server().listen_once();
}

//===----------------------------------------------------------------------===//
// PTS Device
//===----------------------------------------------------------------------===//

static std::string pts_name;

TaskName rpc_wrapper::pts::Name(int channel) {
   // Since we stored the counter in task.channel, we can just return that
   if (channel <= 0) {
      throw std::invalid_argument{"invalid pts channel"};
   }
   TaskName path{};
   pts_name.copy(path.name, TaskName::MaxNameLength);
   return path;
}

void Defer_Read(int, int channel, us_t ttl) {
   const auto sender = rpc::server().sender_tid();
   if (channel == 0) {
      // Slave channel: Read from RX (M->S) buffer. Block if there's no data.
      if (!rx_buf_.empty()) {
         rpc::defer_reply<rpc_wrapper::io::Read>(sender, rx_buf_.peek());
         rx_buf_.pop();
      } else if(ttl == 0_us) {
         slave_waiting_ = sender;
         slave_packet_ = std::nullopt;
      } else {
         // FIXME(kevin): The timeout for PTMX is actually not implemented
         rpc::defer_reply<rpc_wrapper::io::Read>(sender, empty_rx_packet);
      }
   } else {
      // Master channel: Read from TX (S->M) buffer.
      // If a slave is blocked on Write(), then defer to that.
      if (slave_waiting_ != tid_t::INVALID && slave_packet_ != std::nullopt) {
         rpc::defer_reply<rpc_wrapper::io::Read>(sender, slave_packet_.value());
         rpc::defer_reply<rpc_wrapper::io::Write>(slave_waiting_);
         slave_waiting_ = tid_t::INVALID;
         slave_packet_ = std::nullopt;
      } else if (!tx_buf_.empty()) {
         rpc::defer_reply<rpc_wrapper::io::Read>(sender, tx_buf_.peek());
         tx_buf_.pop();
      } else {
         // However, if there's no data, don't block and return zero-size buffer
         empty_rx_packet.resize(0);
         rpc::defer_reply<rpc_wrapper::io::Read>(sender, empty_rx_packet);
      }
   }
}

void Defer_Write(TxPacket pkt) {
   const auto sender = rpc::server().sender_tid();
   const int channel = pkt.metadata().channel;
   if (channel == 0) {
      // Slave channel: Write to TX (S->M) buffer. Block if it's full
      if (tx_buf_.can_fit(pkt)) {
         tx_buf_.push(pkt);
         rpc::defer_reply<rpc_wrapper::io::Write>(sender);
      } else {
         slave_waiting_ = sender;
         slave_packet_ = pkt;
      }
   } else {
      // Master channel: Write to RX (M->S) buffer.
      // If a slave is waiting blocked on Read(), then defer to that.
      // Otherwise, don't block and just silently fail.
      if (slave_waiting_ != tid_t::INVALID) {
         rpc::defer_reply<rpc_wrapper::io::Read>(slave_waiting_, pkt);
         slave_waiting_ = tid_t::INVALID;
         slave_packet_ = std::nullopt;
      } else if (rx_buf_.can_fit(pkt)) {
         rx_buf_.push(pkt);
      }
      rpc::defer_reply<rpc_wrapper::io::Write>(sender);
   }
}

void pts_main(std::string_view path) {
   rpc::server().add_handler<rpc_wrapper::pts::Name>();
   rpc::server().add_deferred<rpc_wrapper::io::Read, Defer_Read>();
   rpc::server().add_deferred<rpc_wrapper::io::Write, Defer_Write>();
   pts_name = path;
   services::register_as(path);
   while (true) rpc::server().listen_once();
}

//===----------------------------------------------------------------------===//
// main()
//===----------------------------------------------------------------------===//

void main() {
   if (thread::argc() == 2) {
      // One argument means we are the server, and the pts priority is the arg
      auto arg1 = thread::argv(1);
      auto result = std::from_chars(arg1.data(), arg1.data() + arg1.size(), pts_priority);
      if (result.ec == std::errc::invalid_argument) {
         throw std::invalid_argument{"expect 1st argument to be an integer"};
      }
      ptmx_main();
   } else if (thread::argc() == 3) {
      auto path = thread::argv(1);
      if (!path.starts_with("/dev/pts/")) {
         throw std::invalid_argument{"expect 1st argument to be of form /dev/pts/N"};
      }
      pts_main(path);
   } else {
      throw std::runtime_error{"expected 1 or 2 arguments"};
   }
}
