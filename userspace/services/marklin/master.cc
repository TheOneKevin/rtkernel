#include <user/rpc.h>
#include <user/services.h>

#include <exception>
#include <stdexcept>
#include <unordered_map>

#include "marklin.h"
#include "rpc_wrapper/interface.h"
#include "rpc_wrapper/marklin.h"
#include "track_graph.h"
#include "train.h"
#include "user/rpc.h"

using namespace user;
namespace rpc_pub = rpc_wrapper::marklin;
using namespace rpc_pub::_;

//===----------------------------------------------------------------------===//
// Data structures and states
//===----------------------------------------------------------------------===//

// Sequencer ID -> Train ID
static std::unordered_map<tid_t, uint8_t> map_seq2train;
// Train ID -> Train
static std::unordered_map<uint8_t, Train> map_id2train;

struct SensorWaiter {
   tid_t id;
   tick_t ttl;
   uint8_t payload;
};

static struct SensorState {
   RawSensorData last_data;
   struct {
      tick_t last_trigger_time;
      std::vector<SensorWaiter> waiting_seqs;
   } states[5][16];
} sensors{};

static int seq_prio;
static FILE* marklin_fp;
static SensorRecording sensor_data{};
static bool enable_sensor_recording = false;
static bool switches_managed = true;

/**
 * @brief
 * If a sequencer sends us a message, but it is not reigstererd or dead,
 * then raise an exception to kill it.
 */
static void ensure_sequencer(tid_t seq_id) {
   if (map_seq2train.find(seq_id) == map_seq2train.end()) {
      throw std::exception{};
   }
}

//===----------------------------------------------------------------------===//
// General public API functions
//===----------------------------------------------------------------------===//

void update_switches(SwitchState new_state, bool force) {
   auto& track = TrackGraph::inst();
   // Perform a diff of the switch states
   auto diff = new_state.value() ^ track.sw_state().value();
   // Send the command only if there are differences
   int changes = 0;
   for (int i = 1; i <= 22; i++) {
      const uint32_t mask = 1UL << i;
      if (!(diff & mask) && !force) continue;
      auto sw = SwitchState::get_switch_for_bit_pos(i);
      auto ty = new_state.get_switch_type(sw);
      putc(ty == SwitchState::Type::CURVED ? 0x22 : 0x21, marklin_fp);
      putc(sw, marklin_fp);
      changes++;
   }
   if (changes) {
      putc(0x20, marklin_fp);
      std::fflush(marklin_fp);
      // Remember to update the track graph switch state
      track.update_switch(new_state);
   }
}

Train& get_train_by_id(uint8_t id) {
   auto it = map_id2train.find(id);
   if (it == map_id2train.end()) {
      throw std::runtime_error{"Tried to grab non-existent train"};
   }
   return it->second;
}

//===----------------------------------------------------------------------===//
// Private server functions (called by child threads)
//===----------------------------------------------------------------------===//

static void Defer_SetTrainSpeed(unsigned speed) {
   const auto seq_id = rpc::server().sender_tid();
   ensure_sequencer(seq_id);
   const auto train_id = map_seq2train[seq_id];
   auto& train = get_train_by_id(train_id);
   // Forward command to the sequencer's train
   train.set_train_speed(speed);
   rpc::defer_reply<seq::SetTrainSpeed>(seq_id);
}

static void Defer_WaitForSensor(SensorId sensor, tick_t ttl, uint8_t payload) {
   const auto seq_id = rpc::server().sender_tid();
   ensure_sequencer(seq_id);
   // Is this state active? If so, just send the reply now
   const auto bank = sensor.bank - 'A';
   const uint16_t mask = 1 << (16 - sensor.index);
   if (is_log_enabled(LogType::SensorNotification)) {
      const auto train_id = map_seq2train[seq_id];
      user::log("[Train %d] Waiting for %c%d with TTL = %ld\r\n", train_id, sensor.bank,
                sensor.index, ttl);
   }
   if (sensors.last_data.data[bank] & mask) {
      rpc::defer_reply<seq::WaitForSensor>(seq_id);
   }
   // Otherwise, wait for the rising edge
   sensors.states[bank][sensor.index - 1].waiting_seqs.emplace_back(seq_id, ttl, payload);
}

static void Defer_CoroNotify(SequenceCommand::Op cmd, SequenceCommand::CoFunc fn_id) {
   const auto seq_id = rpc::server().sender_tid();
   ensure_sequencer(seq_id);
   const auto train_id = map_seq2train[seq_id];
   auto& train = get_train_by_id(train_id);
   // Forward command to the sequencer's train
   train.on_coro_command(cmd, fn_id);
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
         SensorId id{.bank = (char)((char)bank + 'A'), .index = (unsigned char)(16 - i)};
         if (is_log_enabled(LogType::SensorNotification)) {
            user::log("Sensor tripped: %c%d\r\n", id.bank, id.index);
         }
         // Record the trigger time
         auto& sensor = sensors.states[bank][id.index - 1];
         sensor.last_trigger_time = raw.time;
         if (enable_sensor_recording) {
            sensor_data.events.emplace_back(id, raw.time);
         }
         // And unblock all the sequencers waiting on the rising edge. Notify
         // the train the sequencer belongs to that the sensor has tripped.
         while (!sensor.waiting_seqs.empty()) {
            auto who = sensor.waiting_seqs.back();
            get_train_by_id(map_seq2train[who.id]).on_next_sensor_hit(raw.time, who.payload);
            rpc::defer_reply<seq::WaitForSensor>(who.id);
            sensor.waiting_seqs.pop_back();
         }
      }
   }
   // Now, test for TTL. If we miss a sensor, let the train know and wake the sequencer up.
   for (int bank = 0; bank < 5; bank++) {
      for (int i = 0; i < 16; i++) {
         const SensorId id{.bank = (char)(bank + 'A'), .index = (unsigned char)(i + 1)};
         const tick_t time = raw.time;
         std::erase_if(sensors.states[bank][i].waiting_seqs, [time, id](SensorWaiter x) {
            // Should never timeout on a sensor with payload = 2
            if (x.payload == 2) return false;
            bool expired = (x.ttl < time);
            if (expired) {
               get_train_by_id(map_seq2train[x.id]).on_sensor_miss(id, x.payload);
               rpc::defer_reply<seq::WaitForSensor>(x.id);
            }
            return expired;
         });
      }
   }
   sensors.last_data = raw;
}

//===----------------------------------------------------------------------===//
// Public server functions
//===----------------------------------------------------------------------===//

void rpc_pub::ReplaceSequence(SerializedSequenceT seq) {
   const auto caller = rpc::server().sender_tid();
   const int train_id = seq.metadata().channel;
   get_train_by_id(train_id).on_user_new_sequence(caller, std::move(seq), false);
}

static void Defer_ReplaceSequenceAndWait(SerializedSequenceT seq) {
   const auto caller = rpc::server().sender_tid();
   const int train_id = seq.metadata().channel;
   auto& train = get_train_by_id(train_id);
   get_train_by_id(train_id).on_user_new_sequence(caller, std::move(seq), true);
}

int rpc_pub::RegisterTrain(int train, NodeId node) {
   if (map_id2train.find(train) == map_id2train.end()) {
      // Start a sequencer thread
      thread::args args{};
      args.putarg("sequencer");
      auto id = thread::create(seq_prio, thread::current_name(), args);
      // Create the train structure
      map_id2train.emplace(train, std::forward<Train>(Train(train, marklin_fp, id)));
      map_seq2train[id] = train;
      // Send the Marklin GO command
      std::putc(0x60, marklin_fp);
      std::fflush(marklin_fp);
      user::log("Registering the train ID %d tid = %d\r\n", train, (int)id);
   } else {
      user::log("Warning: Already registered train id=%d\r\n", train);
   }
   // Now set the train's location
   return map_id2train.find(train)->second.on_location_changed(node);
}

void rpc_pub::StartRecordingSensors() {
   // Reset the recorded data
   enable_sensor_recording = true;
   sensor_data.events.clear();
}

void rpc_pub::StopRecordingSensors() {
   // Just set this global flag
   enable_sensor_recording = false;
}

SensorRecording::Packet rpc_pub::DumpSensorRecording(int page) {
   // Dump the buffer at the page
   return sensor_data.serialize(page);
}

GlobalState rpc_pub::QueryState() {
   // ...
   return GlobalState{.switches = TrackGraph::inst().sw_state()};
}

void rpc_pub::ControlTrain(TrainControl ctl) {
   int train_id = ctl.cmd.train_id;
   // We will handle the remove command here
   if (ctl.cmd.remove) {
      // Sanity check the arguments to sanitize erroneous requests
      auto tr = map_id2train.find(ctl.cmd.train_id);
      if (tr == map_id2train.end()) return;
      const auto seq_id = tr->second.sequencer();
      auto sq = map_seq2train.find(seq_id);
      if (sq == map_seq2train.end()) return;
      // Remove any segments the train is holding
      TrackGraph::inst().pop_all_segments(tr->first);
      // Remove the sequencer from all queues and data structures
      for (int bank = 0; bank < 5; bank++) {
         for (int i = 0; i < 16; i++) {
            std::erase_if(sensors.states[bank][i].waiting_seqs,
                          [seq_id](SensorWaiter x) { return x.id == seq_id; });
         }
      }
      map_seq2train.erase(sq);
      map_id2train.erase(tr);
      // Finally, repond to any deferred RPC packets
      rpc::reply_error(seq_id);
   } else {
      get_train_by_id(train_id).on_user_train_control(ctl);
   }
}

void rpc_pub::ControlSwitches(bool managed, SwitchState new_state) {
   // If it is not managed, then let the trains know and forcibly set the
   // switch states. This may be dangerous.
   if (managed != switches_managed) {
      switches_managed = managed;
      for (auto& [k, v] : map_id2train) v.on_switch_mode_change();
   }
   if (!managed) {
      update_switches(new_state, false);
   }
}

//===----------------------------------------------------------------------===//
// Main server thread
//===----------------------------------------------------------------------===//

bool are_switches_managed() { return switches_managed; }

void marklin_master_main(int child_prio) {
   seq_prio = child_prio;
   // FIXME(kevin): Block until /dev/ttyS3 is available?
   services::who_is("/dev/ttyS3");
   marklin_fp = fopen("/dev/ttyS3", "rw");

   // Set the switches to a predictable state
   update_switches(SwitchState{}, true);

   // Start the s88 polling thread
   {
      thread::args args{};
      args.putarg("s88poll");
      thread::create(child_prio, thread::current_name(), args);
   }

   // Register the sequencer's command handlers
   rpc::server().add_deferred<seq::SetTrainSpeed, Defer_SetTrainSpeed>();
   rpc::server().add_deferred<seq::CoroNotify, Defer_CoroNotify>();
   rpc::server().add_deferred<seq::WaitForSensor, Defer_WaitForSensor>();

   // Register the sensor notifier handler
   rpc::server().add_handler<NotifySensorData>();

   // Register the public functions
   rpc::server().add_handler<rpc_pub::ReplaceSequence>();
   rpc::server().add_handler<rpc_pub::RegisterTrain>();
   rpc::server().add_deferred<rpc_pub::ReplaceSequenceAndWait, Defer_ReplaceSequenceAndWait>();
   rpc::server().add_handler<rpc_pub::StartRecordingSensors>();
   rpc::server().add_handler<rpc_pub::StopRecordingSensors>();
   rpc::server().add_handler<rpc_pub::DumpSensorRecording>();
   rpc::server().add_handler<rpc_pub::QueryState>();
   rpc::server().add_handler<rpc_pub::ControlTrain>();
   rpc::server().add_handler<rpc_pub::ControlSwitches>();

   // Make self visible
   user::services::register_as("/dev/marklin");

   // Listen forever
   while (true) rpc::server().listen_once();
}
