#include <user/rpc.h>

#include <charconv>
#include <cstdio>
#include <cstring>
#include <stdexcept>

#include "rpc_wrapper/interface.h"
#include "user/rpc.h"
#include "user/services.h"
#include "user/thread.h"

using namespace user;
using rpc_wrapper::io::RxPacket;
using rpc_wrapper::io::TxPacket;

//===----------------------------------------------------------------------===//
// PTM Controller
//===----------------------------------------------------------------------===//

static int pts_counter = 0;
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
         .id = pts, .channel = pts_counter /** Channel N is the master */
   };
}

void ptmx_main() {
   rpc::server().add_handler<rpc_wrapper::pts::Open>();
   services::register_as("/dev/ptmx");
   while(true) rpc::server().listen_once();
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

void Defer_Read(int channel, int) {
   if(channel == 0) {
      // ... This is the slave channel ...
   } else {
      // ... This is the master channel ...
   }
}

void Defer_Write(TxPacket pkt) {
   int channel = pkt.metadata().channel;
   if(channel == 0) {
      // ... This is the slave channel ...
   } else {
      // ... This is the master channel ...
   }
}

void pts_main(std::string_view path) {
   rpc::server().add_handler<rpc_wrapper::pts::Name>();
   rpc::server().add_deferred<rpc_wrapper::io::Read, Defer_Read>();
   rpc::server().add_deferred<rpc_wrapper::io::Write, Defer_Write>();
   pts_name = path;
   services::register_as(path);
   while(true) rpc::server().listen_once();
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
