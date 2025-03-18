#include <user/services.h>

#include <stdexcept>

#include "marklin.h"
#include "rpc_wrapper/marklin.h"
#include "user/thread.h"

using namespace rpc_wrapper::marklin::_;
using SequenceType = SequenceCommand::Type;

static void get_default_sequence(Sequencer& seq) {
   seq.reset();
   seq.add(SequenceCommand::GET_NEW_SEQUENCE(SequenceType::ANY_SEQUENCE));
   seq.add(SequenceCommand::GOTO(-1));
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
         SensorId id{.bank = char(args & 0xFF), .index = int(args >> 8)};
         client.invoke<seq::WaitForSensor>(id);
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
      case Op::GOTO: {
         int offset(args);
         seq.pc_ = (seq.pc_ - 1) + offset;
         if (seq.pc_ + 1 > seq.seq_.size() || seq.pc_ + 1 < 0) {
            throw std::runtime_error{"PC ran out of bounds"};
         }
         break;
      }
      case Op::GET_NEW_SEQUENCE: {
         auto stype = static_cast<SequenceType>(args & 0xFF);
         auto buf = client.invoke<seq::GetNewSequence>(stype);
         seq.deserialize(buf);
         return true;
      }
      case Op::NOTIFY_FINISH: {
         client.invoke<seq::NotifyFinish>();
         break;
      }
      default: {
         throw std::runtime_error{"Invalid command type"};
      }
   }
   return false;
}

void SequenceCommand::dump() const {
   auto type = Op{uint8_t(pack_ & 0xFF)};
   auto args = pack_ >> 8;
   auto cmd = Op_to_string(type, "UNKNOWN");
   if (type == Op::GET_NEW_SEQUENCE) {
      auto seq = Type_to_string(SequenceType(args), "UNKNOWN");
      fprintf(stderr, "%s(%s)\r\n", cmd, seq);
   } else if (type == Op::GOTO) {
      fprintf(stderr, "%s(%d)\r\n", cmd, (int)args);
   } else {
      fprintf(stderr, "%s(0x%08llX)\r\n", cmd, args);
   }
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
   for (pc_ = 0; pc_ < seq_.size(); pc_++) {
      auto cmd = seq_[pc_];
      {
         fprintf(stderr, "Running: ");
         cmd.dump();
      }
      if (cmd.run(user::thread::get_parent_tid(), *this)) {
         return true;
      }
   }
   return false;
}
