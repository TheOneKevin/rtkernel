#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
#include <user/rpc.h>
#include <user/services.h>

#include <cctype>
#include <charconv>
#include <cstdio>
#include <optional>
#include <random>
#include <string>

#include "rpc_wrapper/interface.h"
#include "rpc_wrapper/marklin.h"
#include "tar/tar.h"
#include "user/thread.h"

using rpc_wrapper::marklin::_::SensorId;
using rpc_wrapper::marklin::_::SequenceCommand;
using rpc_wrapper::marklin::_::Sequencer;

static const char* welcomeText =
      "                __  __          _   _ _      ___           \r\n"
      "   ~~~~ ____   |  \\/  |__ _ _ _| |_| (_)_ _ / __| ___ __ _ \r\n"
      "  Y_,___|[]|   | |\\/| / _` | '_| / / | | ' \\\\__ \\/ -_) _` |\r\n"
      " {|_|_|_|__|:-:|_|  |_\\__,_|_| |_\\_\\_|_|_||_|___/\\___\\__, |\r\n"
      "//oo---OO=OO                                            |_|\r\n";

static const char* promptText1 =
      "---[           Enter your LUA script. Keyboard shortcuts below.            ]---\r\n"
      "---[       \e[7m^D\e[0m submit, \e[7m^X\e[0m cancel entry, \e[7mEnter\e[0m new line, "
      "\e[7m^K\e[0m clear line       ]---\r\n"
      ">>> ";
static const char* promptText2 = "Sumbitted!\r\n";
static user::rpc::client* marklin = nullptr;
static int train_id = -1;
static Sequencer seq{};
std::mt19937 engine(658);

//===----------------------------------------------------------------------===//
// Lua function definitions
//===----------------------------------------------------------------------===//

static int l_tc_bind(lua_State* L) {
   // Extract and sanity check the arguments
   if (!lua_isinteger(L, 1)) {
      return luaL_error(L, "Expected integer (train id) as 1st argument");
   }
   // Return a nil value
   lua_pushnil(L);
   // Store the ID as that will be the global context we use
   int id = lua_tointeger(L, 1);
   train_id = id;
   seq.reset();
   return LUA_OK;
}

static int l_tc_locate(lua_State* L) {
   // Extract and sanity check the arguments
   if (train_id == -1) {
      return luaL_error(L, "Train must be initialized");
   }
   if (!lua_isstring(L, 1)) {
      return luaL_error(L, "Expected string (node name) as 1st argument");
   }
   const char* loc = lua_tostring(L, 1);
   const char* loc_start;
   char name[3];
   size_t loc_len = strlen(loc);
   int id;
   if (loc_len < 2) {
      return luaL_error(L, "Node name incorrect");
   }
   if (loc[0] == 'E' && loc[1] == 'N') {
      loc_start = loc + 2;
      name[0] = 'E';
      name[1] = 'N';
      name[2] = 0;
   } else if (loc[0] >= 'A' && loc[0] <= 'E') {
      loc_start = loc + 1;
      name[0] = loc[0];
      name[1] = 0;
   } else {
      return luaL_error(L, "Node name incorrect");
   }
   {
      auto result = std::from_chars(loc_start, loc + loc_len, id);
      if (result.ec == std::errc::invalid_argument) {
         return luaL_error(L, "Node name incorrect");
      }
   }
   int rc = marklin->invoke<rpc_wrapper::marklin::RegisterTrain>(
         train_id, rpc_wrapper::marklin::NodeId{.str_id{name[0], name[1]}, .num_id = id});
   if (rc != 0) {
      return luaL_error(L, "Failed to register and set train location");
   }
   // Return a nil value
   lua_pushnil(L);
   return LUA_OK;
}

static int l_tc_set_switch(lua_State* L) {
   using SwitchType = rpc_wrapper::marklin::SwitchState::Type;

   // Extract and sanity check the arguments
   if (!lua_isinteger(L, 1)) {
      return luaL_error(L, "Expected integer (switch index) as 1st argument");
   }
   if (!lua_isstring(L, 2)) {
      return luaL_error(L, "Expected string (C or S) as 2nd argument");
   }
   int idx = lua_tointeger(L, 1);
   if (!(idx >= 1 && idx <= 18 || idx >= 0x99 && idx <= 0x9C)) {
      return luaL_error(L, "Switch index out of bounds");
   }
   const char* sw_ty = lua_tostring(L, 2);
   bool is_S = !strcmp(sw_ty, "S");
   bool is_C = !strcmp(sw_ty, "C");
   if (!(is_S || is_C)) {
      return luaL_error(L, "Invalid switch type");
   }
   // Return a nil value
   lua_pushnil(L);

   // This is inefficient but it's a test script, so, whatever
   auto st = marklin->invoke<rpc_wrapper::marklin::QueryState>();
   st.switches.set_switch(idx, is_S ? SwitchType::STRAIGHT : SwitchType::CURVED);
   marklin->invoke<rpc_wrapper::marklin::ControlSwitches>(false, st.switches);
   return LUA_OK;
}

static int l_tc_submit(lua_State* L) {
   rpc_wrapper::marklin::_::SerializedSequenceT buf{};
   bool should_block = false;
   if (lua_isboolean(L, 1)) {
      should_block = lua_toboolean(L, 1);
   } else if (!lua_isnoneornil(L, 1)) {
      return luaL_error(L, "Expected bool or nil as 1st argument");
   }
   seq.serialize(train_id, buf);
   buf.metadata().channel = train_id;
   if (should_block) {
      marklin->invoke<rpc_wrapper::marklin::ReplaceSequenceAndWait>(std::move(buf));
   } else {
      marklin->invoke<rpc_wrapper::marklin::ReplaceSequence>(std::move(buf));
   }
   // Return a nil value
   lua_pushnil(L);
   return LUA_OK;
}

static int l_train_start_recording_sensors(lua_State* L) {
   marklin->invoke<rpc_wrapper::marklin::StartRecordingSensors>();
   // Return a nil value
   lua_pushnil(L);
   return LUA_OK;
}

static int l_train_stop_recording_sensors(lua_State* L) {
   marklin->invoke<rpc_wrapper::marklin::StopRecordingSensors>();
   // Return a nil value
   lua_pushnil(L);
   return LUA_OK;
}

static int l_train_dump_sensors(lua_State* L) {
   // TODO(kevin)
   // Return a table of {Sensor, Data} pairs
   lua_pushnil(L);
   return LUA_OK;
}

static int l_tc_ctl(lua_State* L) {
   using rpc_wrapper::marklin::TrainControl;
   // Extract and sanity check the arguments
   if (train_id == -1) {
      return luaL_error(L, "Train must be initialized");
   } else if (!lua_isstring(L, 1)) {
      return luaL_error(L, "Expected string (op name) as 1st argument");
   }
   const char* ctl = lua_tostring(L, 1);
   if (!strcmp(ctl, "speed")) {
      if (!lua_isinteger(L, 2)) {
         return luaL_error(L, "Expected integer (speed) as 2nd argument");
      }
      int speed = lua_tointeger(L, 2);
      if (speed < 0 || speed > 14) {
         return luaL_error(L, "Invalid speed level provided");
      }
      marklin->invoke<rpc_wrapper::marklin::ControlTrain>(TrainControl{
            .cmd{
                  .set_speed_level = 1,
                  .train_id = (uint8_t)train_id,
            },
            .new_speed_level = (uint8_t)speed,
      });
   } else if (!strcmp(ctl, "route")) {
      static std::optional<SensorId> last = std::nullopt;
      if (!lua_isstring(L, 2)) {
         return luaL_error(L, "Expected string (sensor name) as 2nd argument");
      } else if (!lua_isinteger(L, 3)) {
         return luaL_error(L, "Expected integer (offset) as 3rd argument");
      }
      const char* sensor = lua_tostring(L, 2);
      SensorId id{};
      SensorId invalid_sensors[] = {
            {'A', 1}, {'A', 13}, {'A', 10}, {'A', 8}, {'A', 5},  {'A', 3}, {'B', 7},
            {'B', 8}, {'B', 11}, {'B', 12}, {'B', 9}, {'B', 10}, {'C', 3}, {'C', 4},
      };

      if (!strcmp(sensor, "random")) {
         while (true) {
            std::uniform_int_distribution<int> letter_dist(0, 4);
            id.bank = 'A' + letter_dist(engine);
            std::uniform_int_distribution<int> number_dist(1, 16);
            id.index = number_dist(engine);

            bool is_invalid = false;
            for (auto& is : invalid_sensors) {
               if (id == is) {
                  is_invalid = true;
                  break;
               }
            }

            if (id == last) is_invalid = true;
            if (!is_invalid) break;
         }
      } else {
         if (!(sensor[0] >= 'A' && sensor[0] <= 'E')) {
            return luaL_error(L, "Invalid sensor name provided");
         }
         id.bank = sensor[0];
         auto result = std::from_chars(&sensor[1], sensor + strlen(sensor), id.index);
         if (result.ec == std::errc::invalid_argument) {
            return luaL_error(L, "Invalid sensor name provided");
         }
      }
      last = id;
      int offset = lua_tointeger(L, 3);
      user::log("Routing the train %d to %c%d%+d\r\n", train_id, id.bank, id.index, offset);
      marklin->invoke<rpc_wrapper::marklin::ControlTrain>(TrainControl{
            .cmd{
                  .set_destination = 1,
                  .train_id = (uint8_t)train_id,
            },
            .new_destination{
                  .where = id,
                  .offset_mm = (int16_t)offset,
            },
      });
   } else if (!strcmp(ctl, "remove")) {
      marklin->invoke<rpc_wrapper::marklin::ControlTrain>(TrainControl{.cmd{
            .remove = 1,
            .train_id = (uint8_t)train_id,
      }});
      std::printf("Unregistering train %d\r\n", train_id);
   } else {
      return luaL_error(L, "Unknown train control command");
   }
   return LUA_OK;
}

static int l_tc_seq(lua_State* L) {
   using Op = SequenceCommand::Op;
   using CoFunc = SequenceCommand::CoFunc;
   // Extract and sanity check the arguments
   if (train_id == -1) {
      return luaL_error(L, "Train must be initialized");
   }
   if (!lua_isinteger(L, 1)) {
      return luaL_error(L, "Expected integer (command opcode) as 1st argument");
   }
   auto opcode = Op(lua_tointeger(L, 1));
   if ((int)opcode >= (int)Op::LAST_MEMBER || (int)opcode < 0) {
      return luaL_error(L, "Invalid opcode as first argument");
   }

   // For each opcode, we extract the arguments separately
   switch (opcode) {
      case Op::DELAY: {
         if (!lua_isinteger(L, 2)) return luaL_error(L, "DELAY expects 1 integer");
         int delay = lua_tointeger(L, 2);
         if (delay < 0) return luaL_error(L, "DELAY amount must be > 0");
         seq.add(SequenceCommand::DELAY(tick_t(delay)));
         break;
      }
      case Op::NOP: {
         seq.add(SequenceCommand::NOP());
         break;
      }
      case Op::SET_SPEED: {
         if (!lua_isinteger(L, 2)) return luaL_error(L, "SET_SPEED expects 1 integer");
         int speed = lua_tointeger(L, 2);
         if (speed < 0 || speed > 14) return luaL_error(L, "Speed must be [0, 14]");
         seq.add(SequenceCommand::SET_SPEED(speed));
         break;
      }
      case Op::WAIT_FOR_SENSOR: {
         if (!lua_isstring(L, 2)) return luaL_error(L, "WAIT_FOR_SENSOR expects string as 1st arg");
         if (!lua_isinteger(L, 3)) return luaL_error(L, "WAIT_FOR_SENSOR expects int as 2nd arg");
         auto ttl = lua_tointeger(L, 3);
         auto sensor = lua_tostring(L, 2);
         auto bank = sensor[0];
         int bank_idx = (int)bank - (int)'A';
         if (bank_idx < 0 || bank_idx > 5) {
            return luaL_error(L, "WAIT_FOR_SENSOR invalid sensor bank");
         }
         auto sv = std::string_view{&sensor[1]};
         unsigned char idx;
         auto result = std::from_chars(sv.data(), sv.data() + sv.size(), idx);
         if (result.ec == std::errc::invalid_argument || idx < 1 || idx > 16) {
            return luaL_error(L, "WAIT_FOR_SENSOR invalid sensor index");
         }
         if (ttl <= 0) {
            return luaL_error(L, "WAIT_FOR_SENSOR invalid TTL. Note TTL > 0.");
         }
         seq.add(SequenceCommand::WAIT_FOR_SENSOR(SensorId{.bank = bank, .index = idx},
                                                  tick_t{uint64_t(ttl)}, 0));
         break;
      }
      case Op::CO_CALL: {
         if (!lua_isinteger(L, 2)) return luaL_error(L, "CO_CALL expects 1 integer arg");
         auto ty = CoFunc(lua_tointeger(L, 2));
         if ((int)ty >= (int)CoFunc::LAST_MEMBER || (int)ty < 0)
            return luaL_error(L, "Invalid SequenceType value for CO_CALL");
         seq.add(SequenceCommand::CO_CALL(ty));
         break;
      }
      case Op::CO_RESUME: {
         seq.add(SequenceCommand::CO_RESUME());
         break;
      }
      default: {
         return luaL_error(L, "Unknown sequence command opcode");
      }
   }

   // Return a nil value
   lua_pushnil(L);
   return LUA_OK;
}

static int l_exit(lua_State*) {
   user::thread::exit(0);
   return LUA_OK;
}

static int l_load(lua_State* L) {
   if (!lua_isstring(L, 1)) {
      return luaL_error(L, "Expected string (file name) as 1st argument");
   }
   auto filename = std::string_view{lua_tostring(L, 1)};
   tar::File const* image = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!filename.compare(file.header->name)) {
         image = &file;
         break;
      }
   }
   if (!image) {
      return luaL_error(L, "Cannot find the file");
   }
   // Copy the contents into our address space and run it
   std::string buf{(const char*)image->file};
   luaL_dostring(L, buf.c_str());
   return LUA_OK;
}

static std::vector<std::string> global_imports;

static int l_import(lua_State* L) {
   if (!lua_isstring(L, 1)) {
      return luaL_error(L, "Expected string (file name) as 1st argument");
   }
   auto filename = std::string_view{lua_tostring(L, 1)};
   tar::File const* image = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!filename.compare(file.header->name)) {
         image = &file;
         break;
      }
   }
   if (!image) {
      return luaL_error(L, "Cannot find the file");
   }
   // Copy the contents into our address space and run it
   std::printf("Importing %s into the global context\r\n", filename.data());
   global_imports.emplace_back((const char*)image->file);
   return LUA_OK;
}

//===----------------------------------------------------------------------===//
// Lua environment setup
//===----------------------------------------------------------------------===//

static void print_lua_error(lua_State* L) {
   // Grab the error message
   const char* msg = lua_tostring(L, -1);
   if (msg == nullptr) msg = "(error message not a string)";

   // Print the message to the console
   std::printf("%s\r\n", msg);

   // Remove message
   lua_pop(L, 1);
}

#define ADD_TABLE_METHOD(name, c_fn) \
   do {                              \
      lua_pushcfunction(L, c_fn);    \
      lua_setfield(L, -2, name);     \
   } while (0);

static void run_script(const char* buf, size_t length) {
   // Create the Lua interpreter state
   lua_State* L = luaL_newstate();
   luaL_openlibs(L);

   // Initialize the `train` object
   lua_newtable(L);
   ADD_TABLE_METHOD("bind", l_tc_bind);
   ADD_TABLE_METHOD("set_switch", l_tc_set_switch);
   ADD_TABLE_METHOD("submit", l_tc_submit);
   ADD_TABLE_METHOD("seq", l_tc_seq);
   ADD_TABLE_METHOD("locate", l_tc_locate);
   ADD_TABLE_METHOD("ctl", l_tc_ctl);
   lua_setglobal(L, "tc");
   lua_pushcfunction(L, l_exit);
   lua_setglobal(L, "exit");
   lua_pushcfunction(L, l_load);
   lua_setglobal(L, "load");
   lua_pushcfunction(L, l_import);
   lua_setglobal(L, "import");

   for (auto buf : global_imports) {
      luaL_dostring(L, buf.c_str());
   }

   // Add the enum values to the global scope
   {
      using Op = SequenceCommand::Op;
      using CoFunc = SequenceCommand::CoFunc;
      for (int i = 0; i < (int)Op::LAST_MEMBER; i++) {
         lua_pushinteger(L, (lua_Integer)i);
         lua_setglobal(L, SequenceCommand::Op_to_string(Op(i), ""));
      }
      for (int i = 0; i < (int)CoFunc::LAST_MEMBER; i++) {
         lua_pushinteger(L, (lua_Integer)i);
         lua_setglobal(L, SequenceCommand::CoFunc_to_string(CoFunc(i), ""));
      }
   }

   // Reset global state
   train_id = -1;

   // Load (parse) the string
   if (luaL_loadbuffer(L, buf, length, "User Input") != LUA_OK) {
      std::printf("\e[1;37;41mFailed to load LUA script.\e[0m Reason:\r\n");
      print_lua_error(L);
      lua_close(L);
      return;
   }

   // Run the string
   if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
      std::printf("\e[1;37;41mFailed to run LUA script.\e[0m Reason:\r\n");
      print_lua_error(L);
      lua_close(L);
      return;
   }

   // Dispose of the interpretor
   lua_close(L);
}

//===----------------------------------------------------------------------===//
// Main function
//===----------------------------------------------------------------------===//

void main() {
   marklin = &user::services::who_is("/dev/marklin");
   std::printf("%s\r\n", welcomeText);
   std::printf("%s", promptText1);
   std::fflush(stdout);

   // Allocate a buffer and set the cursor location in this buffer
   static constexpr int BufferSize = 1024;
   int bufpos = 0, linepos = 0;
   auto buffer = new char[BufferSize + 1];

   while (true) {
      int ch = std::getc(stdin);
      if (ch == 0x3 /* ^C */) {
         std::printf("\r\nTerminating...\r\n");
         user::thread::exit();
      } else if (ch == 0x4 /* ^D */) {
         std::printf("\r\n%s", promptText2);
         std::fflush(stdout);
         buffer[bufpos + 1] = 0;
         run_script(buffer, bufpos);
         bufpos = 0;
         linepos = 0;
         std::printf("%s", promptText1);
         std::fflush(stdout);
      } else if ((ch == '\r' || ch == '\n') && bufpos < BufferSize) {
         buffer[bufpos++] = '\n';
         linepos = bufpos;
         std::printf("\r\n>>> ");
         std::fflush(stdout);
      } else if (ch == 0x18 /* ^X */) {
         std::printf("\r\nCancelled\r\n");
         std::printf("%s", promptText1);
         std::fflush(stdout);
         bufpos = 0;
         linepos = 0;
         bufpos = 0;
      } else if (ch == 0x0B /* ^K */) {
         bufpos = linepos;
         std::printf("\e[2K\r%s>>> ");
         std::fflush(stdout);
      } else if ((ch == 127 || ch == 8 /* Backspace or DEL */) && (bufpos - linepos) > 0) {
         bufpos--;
         std::printf("\b \b");
         std::fflush(stdout);
      } else if (std::isprint(ch) && bufpos < BufferSize) {
         buffer[bufpos++] = ch;
         std::putchar(ch);
         std::fflush(stdout);
      }
   }
}
