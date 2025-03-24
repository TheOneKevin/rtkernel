#pragma once

#include <core/constants.h>
#include <cxx/utility.h>
#include <stdint.h>
#include <user/rpc.h>

#include <vector>

#include "cxx/utility.h"

namespace rpc_wrapper::marklin::_ {

   /**
    * @brief Describes exactly 1 specific sensor on the track
    */
   struct SensorId {
      char bank;
      int index;
      bool operator==(SensorId const& other) const {
         return other.bank == bank && other.index == index;
      }
      bool operator!=(SensorId const& other) const { return !(other == *this); }
   };

   /// @brief The buffer type to pack the sequence
   using SerializedSequenceT = user::rpc::MessageBuffer<256>;
   class Sequencer;

   /**
    * @brief Represents a single sequence command
    */
   class SequenceCommand final {
      friend class Sequencer;

      //===----------------------------------------------------------------===//
      // Enum definitions
      //===----------------------------------------------------------------===//
   public:
#define CO_CALL_LIST_MACRO(F) F(MoveOneSegment) F(WaitForSequence)
      DECLARE_ENUM(CoFunc, CO_CALL_LIST_MACRO, uint8_t)
      DECLARE_STRING_TABLE(CoFunc, co_func_names, CO_CALL_LIST_MACRO)
#undef CO_CALL_LIST_MACRO
#define SEQUENCE_COMMAND_LIST_MACRO(F) \
   F(NOP)                              \
   F(WAIT_FOR_SENSOR)                  \
   F(DELAY)                            \
   F(SET_SPEED)                        \
   F(CO_CALL)                          \
   F(CO_RESUME)                        \
   F(CO_TAIL)                          \
   F(CO_RETURN)
      DECLARE_ENUM(Op, SEQUENCE_COMMAND_LIST_MACRO, uint8_t)
      DECLARE_STRING_TABLE(Op, op_names, SEQUENCE_COMMAND_LIST_MACRO);
#undef SEQUENCE_COMMAND_LIST_MACRO

      //===----------------------------------------------------------------===//
      // Public static constructors
      //===----------------------------------------------------------------===//
   public:
      static constexpr SequenceCommand WAIT_FOR_SENSOR(SensorId id) {
         uint64_t args = 0;
         args |= uint8_t(id.bank);
         args |= (uint32_t(id.index)) << 8;
         return SequenceCommand(Op::WAIT_FOR_SENSOR, args);
      }
      static constexpr SequenceCommand DELAY(tick_t ticks) {
         return SequenceCommand(Op::DELAY, uint64_t(ticks));
      }
      static constexpr SequenceCommand SET_SPEED(unsigned speed) {
         return SequenceCommand(Op::SET_SPEED, uint32_t(speed));
      }
      static constexpr SequenceCommand CO_CALL(CoFunc fn) {
         return SequenceCommand(Op::CO_CALL, uint8_t(fn));
      }
      static constexpr SequenceCommand CO_TAIL(CoFunc fn) {
         return SequenceCommand(Op::CO_TAIL, uint8_t(fn));
      }
      static constexpr SequenceCommand CO_RESUME() { return SequenceCommand(Op::CO_RESUME, 0); }
      static constexpr SequenceCommand CO_RETURN() { return SequenceCommand(Op::CO_RETURN, 0); }
      static constexpr SequenceCommand NOP() { return SequenceCommand(Op::NOP, 0); }

      //===----------------------------------------------------------------===//
      // Public methods
      //===----------------------------------------------------------------===//
   public:
      void deserialize(uint64_t pack) { pack_ = pack; }
      constexpr uint64_t serialize() const { return pack_; }
      void dump() const;
      constexpr Op type() const { return Op(pack_ & 0xFF); }
      constexpr bool is_terminal() const {
         return type() == Op::CO_RETURN || type() == Op::CO_CALL || type() == Op::CO_RESUME ||
                type() == Op::CO_TAIL;
      }

      //===----------------------------------------------------------------===//
      // Private members
      //===----------------------------------------------------------------===//
   private:
      constexpr SequenceCommand() = default;

      /// @brief Constructor that will automatically bit-pack `type` and `args`
      explicit constexpr SequenceCommand(Op type, uint64_t args = 0)
            : pack_{(args << 8) | uint8_t(type)} {}

      /// @brief Run the command, where `handler` is the RPC server that will be
      /// invoked by the commands and `seq` is the sequence the command belongs to.
      /// Will return true if we should break out of the sequence loop.
      bool run(tid_t handler, Sequencer& seq);

      /// @brief Packed command data (type + args)
      uint64_t pack_;
   };
   static_assert(sizeof(SequenceCommand) == 8);

   /**
    * @brief Command sequencer state
    */
   class Sequencer final {
      friend class SequenceCommand;

   public:
      Sequencer() : seq_{}, pc_{} {}
      DELETE_COPY(Sequencer);
      DELETE_MOVE(Sequencer);
      
      /**
       * @brief Serialize the sequence into a buffer given by `buf`. The train
       * ID of the target sequencer should be in `train`.
       */
      void serialize(int train, SerializedSequenceT& buf) const {
         buf.resize(0);
         uint64_t train_data = train;
         buf.append(&train_data, sizeof(train_data));
         for (auto cmd : seq_) {
            auto data = cmd.serialize();
            buf.append(&data, sizeof(SequenceCommand));
         }
      }
      /// @brief Deserialize the raw binary buffer into the sequence
      void deserialize(SerializedSequenceT&);
      /// @brief Add a command to this sequence.
      void add(SequenceCommand cmd) { seq_.push_back(cmd); }
      /// @brief Runs the seq, only when called from the sequencer thread.
      bool run();
      /// @brief Reset the current sequence to be empty.
      void reset() { pc_ = 0, seq_.clear(); }

      /**
       * @brief Checks if a sequence is valid. A sequence is valid IFF there is
       * exactly 1 terminal operator, and that operator is at the end of the
       * sequence. See `SequenceCommand::is_terminal()`.
       */
      bool validate() {
         if (seq_.empty()) return true;
         bool valid = seq_.back().is_terminal();
         for (auto it = seq_.begin(); it != std::prev(seq_.end()); ++it)
            valid = valid && !it->is_terminal();
         return valid;
      }

   private:
      std::vector<SequenceCommand> seq_;
      int pc_;
   };

   struct SwitchState {
   public:
      enum class Type { CURVED, STRAIGHT };
      constexpr SwitchState() : value_{0} {}
      constexpr explicit SwitchState(uint32_t value) : value_{value} {}
      constexpr Type get_switch_type(unsigned i) const {
         return (value_ & get_bit_mask_for(i)) ? Type::CURVED : Type::STRAIGHT;
      }
      constexpr void set_switch(unsigned i, Type ty) {
         if (ty == Type::CURVED) {
            value_ = value_ | get_bit_mask_for(i);
         } else {
            value_ = value_ & ~get_bit_mask_for(i);
         }
      }
      static constexpr uint32_t get_bit_mask_for(unsigned i) {
         if (i >= 1 && i <= 18) {
            return (1UL << i);
         } else if (i >= 0x99 && i <= 0x9C) {
            return (1UL << (i - 0x99 + 19));
         } else {
            throw std::invalid_argument{"index must be [1, 18] or [0x99, 0x9C]"};
         }
      }
      static constexpr int get_switch_for_bit_pos(unsigned i) {
         if (i >= 1 && i <= 18) {
            return i;
         } else if (i >= 19 && i <= 22) {
            return i - 19 + 0x99;
         } else {
            throw std::invalid_argument{"index must be [1, 22]"};
         }
      }
      constexpr uint32_t value() const { return value_; }

   private:
      uint32_t value_;
   };

   struct SensorRecording {
      using Packet = user::rpc::MessageBuffer<256>;
      static constexpr int EventsPerPage = 30;

      struct Event {
         SensorId id;
         tick_t time;
         Event(SensorId id, tick_t time) : id{id}, time{time} {}
         explicit Event(uint64_t x) {
            time = tick_t(x & 0xFFFF'FFFF);
            id.bank = (x >> 40) & 0xFF;
            id.index = (x >> 32) & 0xFF;
         }
         uint64_t serialize() {
            uint16_t pack1 = (uint16_t)id.bank | ((uint16_t)id.index << 8);
            uint64_t pack2 = (uint64_t)time | (uint64_t)pack1 << 32;
            return pack2;
         }
      };

      std::vector<Event> events{};

      void deserialize(Packet p) {
         auto arr = (uint64_t*)p.data();
         for (int i = 0; i < p.size(); i++) events.emplace_back(arr[i]);
      }

      Packet serialize(int page) {
         Packet p{};
         p.resize(0);
         // Calculate the index of the page
         int i = page * EventsPerPage;
         for (int j = 0; i < events.size() && j < EventsPerPage; i++, j++) {
            uint64_t data = events[i].serialize();
            p.append(&data, 8);
         }
         return p;
      }
   };

} // namespace rpc_wrapper::marklin::_
