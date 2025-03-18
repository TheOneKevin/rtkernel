#include "marklin.h"

#include <user/rpc.h>

#include <queue>
#include <stdexcept>
#include <unordered_map>

#include "rpc_wrapper/interface.h"
#include "rpc_wrapper/marklin.h"
#include "train.h"
#include "user/rpc.h"
#include "user/services.h"

using namespace user;
using namespace rpc_wrapper::marklin::_;
using SequenceType = SequenceCommand::Type;

//===----------------------------------------------------------------------===//
// Data structures and states
//===----------------------------------------------------------------------===//

// Sequencer ID -> Train ID
static std::unordered_map<tid_t, uint8_t> map_seq2train;
// Sequencer ID -> List of waiting callers, used mainly for debug
static std::unordered_map<tid_t, std::queue<tid_t>> map_seq2waiter;
// Train ID -> Train
static std::unordered_map<uint8_t, Train> map_id2train;

static struct SensorState {
   RawSensorData last_data;
   struct {
      tick_t last_trigger_time;
      std::queue<tid_t> waiting_seqs;
   } states[5][16];
} sensors{};
static SwitchState switches{};
static int seq_prio;
static FILE* marklin_fp;

//===----------------------------------------------------------------------===//
// Private helper functions
//===----------------------------------------------------------------------===//

static void update_switches(SwitchState new_state, bool force) {
   // Perform a diff of the switch states
   auto diff = new_state.value() ^ switches.value();
   // Send the command only if there are differences
   int changes = 0;
   for (int i = 1; i <= 22; i++) {
      const uint32_t mask = 1UL << i;
      if (!(diff & mask) && !force) continue;
      auto sw = SwitchState::get_switch_for_bit_pos(i);
      auto ty = new_state.get_switch_type(sw);
      putc(ty == SwitchState::Type::CURVED ? 0x34 : 0x33, marklin_fp);
      putc(sw & 0xFF, marklin_fp);
      changes++;
   }
   if (changes) {
      putc(0x20, marklin_fp);
      std::fflush(marklin_fp);
   }
}

//===----------------------------------------------------------------------===//
// Private server functions (called by child threads)
//===----------------------------------------------------------------------===//

void ::seq::SetTrainSpeed(unsigned speed) {
   const auto seq_id = rpc::server().sender_tid();
   const auto train_id = map_seq2train[seq_id];
   auto& train = map_id2train[train_id];
   train.set_train_speed(speed);
}

static void Defer_GetNewSequence(SequenceType type) {
   const auto seq_id = rpc::server().sender_tid();
   const auto train_id = map_seq2train[seq_id];
   auto& train = map_id2train[train_id];
   train.get_new_sequence(type);
}

static void Defer_WaitForSensor(SensorId sensor) {
   const auto seq_id = rpc::server().sender_tid();
   // Is this state active? If so, just send the reply now
   const auto bank = sensor.bank - 'A';
   const uint16_t mask = 1 << (15 - sensor.index);
   if (sensors.last_data.data[bank] & mask) {
      rpc::defer_reply<seq::WaitForSensor>(seq_id);
   }
   // Otherwise, wait for the rising edge
   sensors.states[bank][sensor.index].waiting_seqs.push(seq_id);
}

void ::seq::NotifyFinish() {
   const auto seq_id = rpc::server().sender_tid();
   auto it = map_seq2waiter.find(seq_id);
   if (it == map_seq2waiter.end()) return;
   auto& q = it->second;
   while(!q.empty()) {
      rpc::defer_reply<rpc_wrapper::marklin::ReplaceSequenceAndWait>(q.back());
      q.pop();
   }
}

void NotifySensorData(RawSensorData raw) {
   for (int bank = 0; bank < 5; bank++) {
      // Detect rising edges
      const uint16_t bits = raw.data[bank];
      const uint16_t changed = bits ^ sensors.last_data.data[bank];
      const uint16_t rising_edge = bits & changed;
      // For each rising edge...
      for (int i = 0; i < 16; i++) {
         if (!(rising_edge & (1 << i))) continue;
         // Record the trigger time
         auto& sensor = sensors.states[bank][15 - i];
         sensor.last_trigger_time = raw.time;
         // And unblock all the sequencers waiting on the rising edge
         while (!sensor.waiting_seqs.empty()) {
            rpc::defer_reply<seq::WaitForSensor>(sensor.waiting_seqs.back());
            sensor.waiting_seqs.pop();
         }
      }
   }
   sensors.last_data = raw;
}

//===----------------------------------------------------------------------===//
// Public server functions
//===----------------------------------------------------------------------===//

void rpc_wrapper::marklin::ReplaceSequence(SerializedSequenceT seq) {
   int train = seq.metadata().channel;
   map_id2train[train].upload_sequence(SequenceType::CUSTOM_SEQUENCE, seq);
}

static void Defer_ReplaceSequenceAndWait(SerializedSequenceT seq) {
   int train_id = seq.metadata().channel;
   auto& train = map_id2train[train_id];
   train.upload_sequence(SequenceType::CUSTOM_SEQUENCE, seq);
   map_seq2waiter[train.sequencer()].push(rpc::server().sender_tid());
}

void rpc_wrapper::marklin::RegisterTrain(int train) {
   if (map_id2train.find(train) != map_id2train.end()) {
      user::log("Already registered train id=%d\r\n", train);
      return;
   }
   // Start a sequencer thread
   thread::args args{};
   args.putarg("sequencer");
   auto id = thread::create(seq_prio, thread::current_name(), args);
   // Create the train structure
   map_id2train[train] = Train(train, marklin_fp, id);
   map_seq2train[id] = train;
}

SwitchState rpc_wrapper::marklin::GetSwitchState() {
   // Just return what our switches are set to right now
   return switches;
}

void rpc_wrapper::marklin::SetSwitchState(SwitchState new_state) {
   // Just update for now
   update_switches(new_state, false);
}

//===----------------------------------------------------------------------===//
// Main server thread
//===----------------------------------------------------------------------===//

void marklin_master_main(int child_prio) {
   seq_prio = child_prio;
   // FIXME(kevin): Block until /dev/ttyS3 is available?
   services::who_is("/dev/ttyS3");
   marklin_fp = fopen("/dev/ttyS3", "rw");

   // Set the switches to a predictable state
   update_switches(switches, true);

   // Start the s88 polling thread
   {
      thread::args args{};
      args.putarg("s88poll");
      thread::create(child_prio, thread::current_name(), args);
   }

   // Register the sequencer's command handlers
   rpc::server().add_handler<seq::SetTrainSpeed>();
   rpc::server().add_deferred<seq::GetNewSequence, Defer_GetNewSequence>();
   rpc::server().add_deferred<seq::WaitForSensor, Defer_WaitForSensor>();
   rpc::server().add_handler<seq::NotifyFinish>();

   // Register the sensor notifier handler
   rpc::server().add_handler<NotifySensorData>();

   // Register the public functions
   rpc::server().add_handler<rpc_wrapper::marklin::ReplaceSequence>();
   rpc::server().add_handler<rpc_wrapper::marklin::RegisterTrain>();
   rpc::server().add_handler<rpc_wrapper::marklin::SetSwitchState>();
   rpc::server().add_handler<rpc_wrapper::marklin::GetSwitchState>();
   rpc::server()
         .add_deferred<rpc_wrapper::marklin::ReplaceSequenceAndWait,
                       Defer_ReplaceSequenceAndWait>();

   // Make self visible
   user::services::register_as("/dev/marklin");

   // Listen forever
   while (true) rpc::server().listen_once();
}
