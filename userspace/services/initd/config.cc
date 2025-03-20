#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
#include <user/rpc.h>
#include <user/thread.h>

#include <cassert>
#include <string>

#include "initd.h"

using namespace user;

//===----------------------------------------------------------------------===//
// LUAC API bindings
//===----------------------------------------------------------------------===//

static bool get_field_int(lua_State* L, const char* name, int& out) {
   lua_getfield(L, 1, name);
   if (lua_isnumber(L, -1)) {
      out = (int)lua_tointeger(L, -1);
   } else {
      lua_pop(L, 1);
      return false;
   }
   lua_pop(L, 1);
   return true;
}

static bool get_field_str(lua_State* L, const char* name, std::string& out) {
   lua_getfield(L, 1, name);
   if (lua_isstring(L, -1)) {
      out = std::string(lua_tostring(L, -1));
   } else {
      lua_pop(L, 1);
      return false;
   }
   lua_pop(L, 1);
   return true;
}

static int l_run(lua_State* L) {
   // Ensure we have a table as the first argument
   if (!lua_istable(L, 1)) {
      return luaL_error(L, "Expected table as the first and only argument");
   }

   // Define the fields we want to extract
   int prio;
   std::string exec;
   user::thread::args args;

   // Extract the "exec" field
   if (!get_field_str(L, "exec", exec)) {
      return luaL_error(L, "exec must be a string");
   }
   user::log("exec = %s\r\n", exec.c_str());

   // Extract the optional "stdio" field
   lua_getfield(L, 1, "stdio");
   if(lua_isstring(L, -1)) {
      auto path = lua_tostring(L, -1);
      args.set_stdio(path);
      user::log("stdio = %s\r\n", path);
   }
   lua_pop(L, 1);

   // Extract the "prio" field as an integer
   if (!get_field_int(L, "prio", prio) || prio <= 0) {
      return luaL_error(L, "prio must be an integer > 0");
   }
   user::log("prio = %d\r\n", prio);

   // Extract 'args' field (optional)
   user::log("args (optional):\r\n");
   lua_getfield(L, 1, "args");
   if (lua_istable(L, -1)) {
      // Calculate the length of the args table
      const int args_count = luaL_len(L, -1);
      // Fill the args array
      for (int i = 1; i <= args_count; i++) {
         lua_rawgeti(L, -1, i);
         if (!lua_isstring(L, -1)) {
            // Pop the non-string value and args table
            lua_pop(L, 2);
            return luaL_error(L, "All elements in args must be strings");
         }
         auto arg = lua_tostring(L, -1);
         user::log("\t\"%s\"\r\n", arg);
         args.putarg(arg);
         // Pop the string value
         lua_pop(L, 1);
      }
   } else if (!lua_isnil(L, -1)) {
      lua_pop(L, 1);
      return luaL_error(L, "args must be a table (array) of strings");
   }
   lua_pop(L, 1);

   // Extract 'env' field (optional)
   user::log("env (optional):\r\n");
   lua_getfield(L, 1, "env");
   if (lua_istable(L, -1)) {
      lua_pushnil(L);
      while (lua_next(L, -2) != 0) {
         // Now -2 is key and -1 is value
         if (!lua_isstring(L, -2) || !lua_isstring(L, -1)) {
            lua_pop(L, 2); // Pop key and value
            lua_pop(L, 1); // Pop env table
            return luaL_error(L, "All env keys and values must be strings");
         }
         // Add the K=V to the environment
         auto k = lua_tostring(L, -2);
         auto v = lua_tostring(L, -1);
         user::log("\t%s=%s\r\n", k, v);
         args.putenv(k, v);
         // Pop value, keep key for next iteration
         lua_pop(L, 1);
      }
   } else if (!lua_isnil(L, -1)) {
      lua_pop(L, 1);
      return luaL_error(L, "env must be a table of string KV pairs");
   }

   // Return a nil value
   lua_pushnil(L);

   // Run the task now
   try {
      auto id = user::thread::create(prio, exec, args);
      user::log("tid = %lld\r\n", id);
   } catch (std::exception& e) {
      return luaL_error(L, e.what());
   }

   return LUA_OK;
}

static int l_spawn_io_server(lua_State* L) {
   // Extract the fields from the table
   int channel, master_prio, rx_prio, tx_prio, ttl_prio, has_ttl;
   if (!get_field_int(L, "channel", channel) || channel < 0)
      return luaL_error(L, "channel must be an integer >= 0");
   if (!get_field_int(L, "master_prio", master_prio) || master_prio < 0)
      return luaL_error(L, "master_prio must be an integer >= 0");
   if (!get_field_int(L, "rx_prio", rx_prio) || rx_prio < 0)
      return luaL_error(L, "rx_prio must be an integer >= 0");
   if (!get_field_int(L, "tx_prio", tx_prio) || tx_prio < 0)
      return luaL_error(L, "tx_prio must be an integer >= 0");
   if (!get_field_int(L, "ttl_prio", ttl_prio) || ttl_prio < 0)
      return luaL_error(L, "ttl_prio must be an integer >= 0");
   if (!get_field_int(L, "has_ttl", has_ttl) || (has_ttl != 0 && has_ttl != 1))
      return luaL_error(L, "has_ttl must be either 0 or 1");

   // Return a nil value
   lua_pushnil(L);

   // Run the iod now
   try {
      tid_t id = thread::create(master_prio, "sbin/iod");
      user::log("Spawn IO server\r\n");
      add_io_config(id, IoConfig{
            .type = IoConfig::Type::Master,
            .channel = (uint8_t)channel,
            .master_prio = (uint8_t)master_prio,
            .rx_prio = (uint8_t)rx_prio,
            .tx_prio = (uint8_t)tx_prio,
            .ttl_prio = (uint8_t)ttl_prio,
            .has_ttl = (uint8_t)has_ttl,
      });
   } catch (std::exception& e) {
      return luaL_error(L, e.what());
   }

   return LUA_OK;
}

//===----------------------------------------------------------------------===//
// Lua environment setup
//===----------------------------------------------------------------------===//

static void print_lua_error(lua_State* L) {
   // Grab the error message
   const char* msg = lua_tostring(L, -1);
   if (msg == nullptr) msg = "(error message not a string)";
   user::log("%s\r\n", msg);
   // Remove message
   lua_pop(L, 1);
}

void read_lua_config(const char* code, const char* name) {
   lua_State* L = luaL_newstate();
   luaL_openlibs(L);

   lua_newtable(L);
   lua_pushcfunction(L, l_run);
   lua_setfield(L, -2, "run");
   lua_pushcfunction(L, l_spawn_io_server);
   lua_setfield(L, -2, "spawn_io_server");
   lua_setglobal(L, "initd");

   if (luaL_loadbuffer(L, code, strlen(code), name) != LUA_OK) {
      user::log("Failed to load LUA script. Reason:\r\n");
      print_lua_error(L);
      lua_close(L);
      exit(-1);
   }
   if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
      user::log("Failed to run LUA script. Reason:\r\n");
      print_lua_error(L);
      lua_close(L);
      exit(-1);
   }
}
