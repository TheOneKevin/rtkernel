#include <jinxes/components.h>
#include <user/rpc.h>
#include <user/services.h>
#include <user/thread.h>

#include <cassert>
#include <charconv>
#include <cstdio>
#include <stdexcept>
#include <system_error>
#include <type_traits>

#include "rpc_wrapper/interface.h"
#include "tmux.h"
#include "user/rpc.h"

using namespace user;

template <typename T>
   requires std::is_integral_v<T>
void parse_args(int i, T& out) {
   std::errc ec;
   auto arg = thread::argv(i);
   ec = std::from_chars(arg.data(), arg.data() + arg.size(), out).ec;
   if (ec == std::errc::invalid_argument) {
      throw std::invalid_argument{"expect 2nd argument to be an integer"};
   }
}

static void RelayPacket(rpc_wrapper::io::RxPacket packet) {
   for (int i = 0; i < packet.size(); i++) {
      tmux::Tmux::inst().on_panel_stdout(packet.metadata().channel, packet.data()[i]);
   }
}

struct PtsStatus {
   rpc_wrapper::ns::Task pts;
   bool capture_input;
};

static PtsStatus GetActivePts() {
   return PtsStatus{
         .pts = tmux::Tmux::inst().current_pts(),
         .capture_input = tmux::Tmux::inst().is_capturing_input(),
   };
}
static void EnterCmdMode() { tmux::Tmux::inst().on_enter_cmd_mode(); }
static void Cmd(char c) { tmux::Tmux::inst().notify_raw_char(c); }
static void Render() { tmux::Tmux::inst().render(); }
static void panel_notifier_main(int panel, tid_t pts, int channel) {
   rpc::client client{pts};
   rpc::client server{thread::get_parent_tid()};
   while (true) {
      auto pkt = client.invoke<rpc_wrapper::io::Read>(0, channel, 0_us);
      if (pkt.size() == 0) {
         user::services::delay(4_ticks);
      } else {
         pkt.metadata().channel = panel;
         server.invoke<RelayPacket>(std::move(pkt));
      }
      user::services::delay(1_ticks);
   }
}

static void input_notifier_main() {
   rpc::client client{tid_t::INVALID};
   rpc::client server{thread::get_parent_tid()};
   rpc_wrapper::io::RxPacket pkt{};
   while (true) {
      int ch = getc(stdin);
      auto p = server.invoke<GetActivePts>();
      if (ch == 0x2) { // ^B
         server.invoke<EnterCmdMode>();
      } else if (ch > 0 && p.capture_input) {
         server.invoke<Cmd>(ch);
      } else if (ch > 0 && !p.capture_input) {
         client.set_tid(p.pts.id);
         pkt.resize(0);
         pkt.metadata().channel = p.pts.channel;
         pkt.append(ch);
         client.invoke<rpc_wrapper::io::Write>(pkt);
      }
   }
}

static void render_notifier_main() {
   rpc::client server{thread::get_parent_tid()};
   while (true) {
      server.invoke<Render>();
      user::services::delay(5_ticks);
   }
}

void main() {
   if (thread::argc() == 1) {
      std::setvbuf(stdout, nullptr, _IOFBF, 0);
      rpc::server().add_handler<RelayPacket>();
      rpc::server().add_handler<GetActivePts>();
      rpc::server().add_handler<EnterCmdMode>();
      rpc::server().add_handler<Cmd>();
      rpc::server().add_handler<Render>();
      {
         thread::args args{};
         args.putarg("__input_notifier");
         thread::create(9, thread::current_name(), args);
      }
      {
         thread::args args{};
         args.putarg("__render_notifier");
         thread::create(9, thread::current_name(), args);
      }
      tmux::Tmux::inst();
      while (true) rpc::server().listen_once();
   } else if (thread::argc() >= 2) {
      auto op = thread::argv(1);
      if (op == "__panel_notifier") {
         int channel, panel_id;
         int64_t tid;
         parse_args(2, panel_id);
         parse_args(3, channel);
         parse_args(4, tid);
         panel_notifier_main(panel_id, tid_t{tid}, channel);
      } else if (op == "__input_notifier") {
         input_notifier_main();
      } else if (op == "__render_notifier") {
         render_notifier_main();
      }
   }
}
