#include <user/services.h>

#include <cstdint>
#include <unordered_map>

#include "marklind.h"
#include "train_data.h"

using namespace marklin;
using namespace marklin::monitor;

// Only record the last update_dist time to calculate how far the train
// has moved since last update
static uint64_t last_update_dist_time = 0;

// Record the time and distance since we hit the first sensor after the train
// start running becuase we want to calibrate the train velocity based on the
// total distance
static uint64_t calibration_start_time = 0;
static uint64_t calibration_distance = 0;

static track::Pos stop_pos = {nullptr, 0};

static constexpr int tick_to_sec = 100;
static std::unordered_map<uint8_t, monitor::TrainState> train_state{};

// FIXME(frank): Assume the train is not heading to an exit
void marklin::monitor::init_train_pos(uint8_t train, const track::Pos& pos) {
   train_state[train] = {
         .last_lv = 0,
         .curr_lv = 0,
         .pos = pos,
   };
}

void marklin::monitor::update_train_pos(uint8_t train) {
   auto it = train_state.find(train);
   if (it == train_state.end()) return;

   TrainState& state = train_state[train];
   // Train is not running, no need to update
   if (state.curr_lv == 0) return;

   int curr_time = user::services::time();
   double v_train = train_data[train][state.curr_lv][state.last_lv].velocity;
   double dist = v_train * (curr_time - last_update_dist_time) / tick_to_sec;
   user::log("Train %d velocity = %d, dist = %d\r\n", train, (int)v_train * 100, (int)dist * 100);

   // Update the train position
   const track::Node* curr_node = state.pos.node;
   int offset = state.pos.offset;

   // 5mm tolerance
   while (std::abs(dist) > 5) {
      const track::Node* next_node = get_next_node(curr_node);
      if (next_node == nullptr) {
         state.pos.offset += dist;
         break;
      }

      // Keep checking if reach the next node
      int next_dist = get_curr_distance(curr_node, next_node);
      if (offset + dist >= next_dist) {
         dist -= (next_dist - offset);
         offset = 0;
         curr_node = next_node;
      } else {
         offset += dist;
         break;
      }
   }

   state.pos = {curr_node, offset};
   last_update_dist_time = curr_time;

   // If we reach the stop pos, stop the train (30mm tolerance)
   bool reach_stop_node = (state.pos.node == stop_pos.node);
   bool reach_stop_offset = (std::abs(state.pos.offset - stop_pos.offset) < 30);
   if (reach_stop_node && reach_stop_offset) {
      cmd::set_train_speed(train, 0);
   }

   user::log("Train pos = %s, offset = %d\r\n", state.pos.node->name, state.pos.offset);
   if (stop_pos.node) {
      user::log("Stop pos = %s, offset = %d\r\n", stop_pos.node->name, stop_pos.offset);
   } else {
      user::log("Stop pos = nullptr\r\n");
   }
   user::log("\r\n");
}

void marklin::monitor::calibrate_train_pos(uint8_t train, Sensor sensor) {
   auto it = train_state.find(train);
   if (it == train_state.end()) return;

   TrainState& state = train_state[train];
   // Train is not running, no need to calibrate
   if (state.curr_lv == 0) return;

   int curr_time = user::services::time();
   // First time hit a sensor since train start running
   if (calibration_start_time == 0) {
      calibration_start_time = curr_time;
      return;
   }

   const track::Node* sensor_node = track::get_sensor_node(sensor);
   const track::Node* curr_node = state.pos.node;
   user::log("Calibrating train %d at sensor %s, curr_node = %p\r\n", train, sensor_node->name,
             curr_node);
   calibration_distance += get_curr_distance(curr_node, sensor_node);

   uint64_t time_passed = (curr_time - calibration_start_time) * tick_to_sec;
   double v_train = (double)calibration_distance / time_passed;

   // Update the train position and data
   state.pos = {sensor_node, 0};
   train_data[train][state.curr_lv][state.last_lv].velocity = v_train;

   user::log("Train pos = %s, offset = %d\r\n", state.pos.node->name, state.pos.offset);
   if (stop_pos.node) {
      user::log("Stop pos = %s, offset = %d\r\n", stop_pos.node->name, stop_pos.offset);
   } else {
      user::log("Stop pos = nullptr\r\n");
   }
   user::log("\r\n");
}

void marklin::monitor::update_train_speed(uint8_t train, uint8_t speed) {
   auto it = train_state.find(train);
   if (it == train_state.end()) return;

   TrainState& state = train_state[train];
   state.last_lv = state.curr_lv;
   state.curr_lv = speed;

   // Train just start running, start updating
   if (state.last_lv == 0 && speed > 0) {
      last_update_dist_time = user::services::time();
      // Calibrate time will set when the train first hit a sensor
   }
}

void marklin::monitor::set_stop_target(uint8_t train, const track::Pos& pos) {
   auto it = train_state.find(train);
   if (it == train_state.end()) return;

   TrainState& state = train_state[train];
   double stop_dist = train_data[train][state.curr_lv][state.last_lv].stop_dist;

   const track::Node* curr_node = pos.node;
   int offset = pos.offset;

   // 5mm tolerance
   while (std::abs(stop_dist) > 5) {
      user::log("stop_dist = %f, offset = %d\r\n", stop_dist, offset);
      const track::Node* prev_node = get_prev_node(curr_node);
      if (prev_node == nullptr) {
         offset -= stop_dist;
         break;
      }

      int prev_dist = get_curr_distance(prev_node, curr_node);
      if (offset >= stop_dist) {
         offset -= stop_dist;
         break;
      } else {
         stop_dist -= offset;
         offset = prev_dist;
         curr_node = prev_node;
      }
   }

   stop_pos = {curr_node, offset};
}

const TrainState& marklin::monitor::get_train_state(uint8_t train) { return train_state[train]; }
