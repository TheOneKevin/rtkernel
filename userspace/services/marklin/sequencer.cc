#include <user/services.h>

#include <stdexcept>

#include "core/constants.h"
#include "marklin.h"
#include "rpc_wrapper/marklin.h"
#include "user/rpc.h"
#include "user/thread.h"

using namespace rpc_wrapper::marklin::_;
using CoFunc = SequenceCommand::CoFunc;

static void get_default_sequence(Sequencer& seq) {
   seq.reset();
   seq.add(SequenceCommand::CO_CALL(CoFunc::WaitForSequence));
}

void sequencer_main() {
   Sequencer seq{};
   while (true) {
      if (!seq.run()) {
         get_default_sequence(seq);
      }
   }
}

bool SequenceCommand::run(tid_t handler, Sequencer& seq) {
   static user::rpc::client client{tid_t::INVALID};
   client.set_tid(handler);
   auto type = Op{uint8_t(pack_ & 0xFF)};
   auto args = pack_ >> 8;
   switch (type) {
      case Op::NOP: {
         user::thread::yield();
         break;
      }
      case Op::WAIT_FOR_SENSOR: {
         SensorId id{
               .bank = char(args & 0xFF),
               .index = (unsigned char)((args >> 8) & 0xFF),
         };
         uint8_t data = (args >> 16) & 0xFF;
         tick_t ttl((args >> 24) & 0xFFFF'FFFF);
         client.invoke<seq::WaitForSensor>(id, ttl + user::services::time(), data);
         break;
      }
      case Op::DELAY: {
         tick_t ticks(args);
         user::services::delay(ticks);
         break;
      }
      case Op::SET_SPEED: {
         unsigned speed(args);
         client.invoke<seq::SetTrainSpeed>(speed);
         break;
      }
      case Op::CO_CALL:
         [[fallthrough]];
      case Op::CO_RESUME: {
         auto fn_id = static_cast<CoFunc>(args & 0xFF);
         auto buf = client.invoke<seq::CoroNotify>(type, fn_id);
         seq.deserialize(buf);
         return true;
      }
      default: {
         throw std::runtime_error{"Invalid command type"};
      }
   }
   return false;
}

void SequenceCommand::dump(char* buf, size_t bufsz) const {
   auto type = Op{uint8_t(pack_ & 0xFF)};
   auto args = pack_ >> 8;
   auto cmd = Op_to_string(type, "UNKNOWN");
   int written = 0;
   if (type == Op::CO_CALL) {
      auto seq = CoFunc_to_string(CoFunc(args), "UNKNOWN");
      written = std::snprintf(buf, bufsz, "%s(%s)", cmd, seq);
   } else {
      written = std::snprintf(buf, bufsz, "%s(0x%08llX)", cmd, args);
   }
   buf[std::max(written, 0)] = 0;
}

void Sequencer::deserialize(SerializedSequenceT& buf) {
   seq_.clear();
   static_assert(sizeof(SequenceCommand) == sizeof(uint64_t));
   auto data = reinterpret_cast<uint64_t*>(buf.data());
   int N = buf.size() / sizeof(SequenceCommand);
   for (int i = 1; i < N; i++) {
      auto cmd = SequenceCommand();
      cmd.deserialize(data[i]);
      seq_.push_back(cmd);
   }
   buf.resize(0);
}

bool Sequencer::run() {
   char buf[256];
   for (pc_ = 0; pc_ < seq_.size(); pc_++) {
      auto cmd = seq_[pc_];
      {
         cmd.dump(buf, sizeof(buf));
         if (is_log_enabled(LogType::Sequencer)) {
            user::log("Running %s\r\n", buf);
         }
      }
      try {
         if (cmd.run(user::thread::get_parent_tid(), *this)) {
            return true;
         }
      } catch (user::rpc::client_error&) {
         // Parent died, that is OK, just exit
         user::log("Sequencer is exiting\r\n");
         user::thread::exit(0);
      }
   }
   return false;
}
