#include <tar/tar.h>
#include <user/rpc.h>
#include <user/thread.h>

#include <cassert>
#include <stdexcept>

#include "initd.h"
#include "rpc_wrapper/interface.h"
#include "user/print.h"

using namespace user;

static std::unordered_map<tid_t, IoConfig> io_configs{};

//===----------------------------------------------------------------------===//
// I/O Service Initialization
//===----------------------------------------------------------------------===//

IoConfig rpc_wrapper::io::_::GetConfig() {
   // Return the config that we stored for this service
   return io_configs[rpc::server().sender_tid()];
}

void add_io_config(tid_t id, IoConfig cfg) {
   auto it = io_configs.find(id);
   if (it != io_configs.end()) {
      throw std::runtime_error{"Duplicate I/O configration"};
   }
   io_configs[id] = cfg;
}

//===----------------------------------------------------------------------===//
// I/O read/write handlers
//===----------------------------------------------------------------------===//

static void Defer_Read(int offset, int channel, us_t) {
   if (channel == VarLogChannel) {
      Defer_Read_VarLog(offset);
   } else {
      throw std::runtime_error{"Invalid read channel"};
   }
}

void rpc_wrapper::io::Write(TxPacket pkt) {
   if (pkt.metadata().channel == VarLogChannel) {
      Write_VarLog(std::move(pkt));
   } else {
      throw std::runtime_error{"Invalid write channel"};
   }
}

//===----------------------------------------------------------------------===//
// Main
//===----------------------------------------------------------------------===//

#ifdef INITD_MAIN

void main() {
   using namespace rpc_wrapper::ns;

   // Set up /var/log before anything else
   {
      std::string path{"/var/log"};
      init_varlog();
      local_register_as(tid_t{0}, path, VarLogChannel);
   }

   // Install all the RPC listeners
   rpc::server().add_handler<RegisterAs>();
   rpc::server().add_handler<TryGetName>();
   rpc::server().add_handler<rpc_wrapper::io::_::GetConfig>();
   rpc::server().add_deferred<rpc_wrapper::io::Read, Defer_Read>();
   rpc::server().add_handler<rpc_wrapper::io::Write>();
   rpc::server().add_deferred<WhoIs, Defer_WhoIs>();

   // Find and run the Lua script
   char const* init_name = nullptr;
   char const* init_lua = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!strcmp("etc/init.lua", file.header->name)) {
         init_lua = (char const*)file.file;
         init_name = file.header->name;
         break;
      }
   }
   if (!init_lua) {
      user::log("Cannot find /etc/init.lua. Exiting now...");
      thread::exit(-1);
   }
   try {
      read_lua_config(init_lua, init_name);
   } catch (std::exception& e) {
      user::log("Exception: %s\r\n", e.what());
   }

   // Start listening for RPC requests
   while (true) rpc::server().listen_once();
}

#endif
