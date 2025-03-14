#pragma once

#include <cxx/utility.h>

#include <array>
#include <cstdint>
#include <vector>

namespace marklin {

   // clang-format off
   // Corresponds to the sensor idx in the track
   #define SENSOR_LIST_MACRO(F) \
      F(A1) F(A2) F(A3) F(A4) F(A5) F(A6) F(A7) F(A8) \
      F(A9) F(A10) F(A11) F(A12) F(A13) F(A14) F(A15) F(A16) \
      F(B1) F(B2) F(B3) F(B4) F(B5) F(B6) F(B7) F(B8) \
      F(B9) F(B10) F(B11) F(B12) F(B13) F(B14) F(B15) F(B16) \
      F(C1) F(C2) F(C3) F(C4) F(C5) F(C6) F(C7) F(C8) \
      F(C9) F(C10) F(C11) F(C12) F(C13) F(C14) F(C15) F(C16) \
      F(D1) F(D2) F(D3) F(D4) F(D5) F(D6) F(D7) F(D8) \
      F(D9) F(D10) F(D11) F(D12) F(D13) F(D14) F(D15) F(D16) \
      F(E1) F(E2) F(E3) F(E4) F(E5) F(E6) F(E7) F(E8) \
      F(E9) F(E10) F(E11) F(E12) F(E13) F(E14) F(E15) F(E16)

   DECLARE_ENUM(Sensor, SENSOR_LIST_MACRO, int);
   DECLARE_STRING_TABLE(Sensor, sensor_names, SENSOR_LIST_MACRO);
   // clang-format on

   void sensor_data_main();

} // namespace marklin

namespace marklin::track {

   // Reference:
   // https://student.cs.uwaterloo.ca/~cs452/W25/track/track_node.h
   // https://student.cs.uwaterloo.ca/~cs452/W25/track/track_data_new.h

   struct Node;
   enum class Type { TrackA, TrackB, UNKOWN };
   enum class SwDir { AHEAD = 0, STRAIGHT = 0, CURVED = 1 };

   enum class NodeType {
      NODE_NONE,
      NODE_SENSOR,
      NODE_BRANCH,
      NODE_MERGE,
      NODE_ENTER,
      NODE_EXIT,
   };

   struct Edge {
      // in millimetres
      int distance;
      Node *src;
      Node *dest;
      Edge *reverse;
      Edge();
   };

   struct Node {
      // Sensor or switch number
      int num;
      const char *name;
      NodeType type;
      // Same location, but opposite direction
      // Sensor: e.g. E7(->) vs E8(<-)
      // Switch: NODE_BRANCH vs NODE_MERGE
      // Other: NODE_ENTER vs NODE_EXIT
      Node *reverse;
      Edge edge[2];
      // Set by cmds (used by NODE_BRANCH only)
      // Show the current direction on track
      SwDir curr_dir;
      Node();
   };

   struct Pos {
      const Node *node;
      int offset;
   };

   void init(Type type);
   Type current_track();
   Sensor get_sensor(uint8_t bank, uint8_t idx);

   const Node *get_prev_node(const Node *node);
   const Node *get_next_node(const Node *node);
   const Node *get_sensor_node(Sensor sensor);
   const Node *get_switch_node(uint8_t sw, bool is_merge);
   const Node *get_special_node(bool is_entry, int id);

   void update_switch(uint8_t sw, bool is_straight);
   int get_curr_distance(const Node *src, const Node *dest);
   double dijkstra(std::vector<const Node *> &path, const Pos &src, const Pos &dest);

} // namespace marklin::track

namespace marklin::cmd {

   void init();
   void set_train_speed(uint8_t train, uint8_t speed);
   // Send speed rv cmd immediately
   void reverse_train(uint8_t train);
   void set_switch(uint8_t sw, char direction);
   void stop_all();

} // namespace marklin::cmd

namespace marklin::sensor {

   constexpr int SensorBankNum = 5;
   constexpr int SensorsPerBank = 16;
   constexpr int SensorNum = 80;
   constexpr int BytesPerSensor = 2;
   constexpr int SensorBytes = 10;
   constexpr int debounce_threshold = 300;

   using Data = std::array<uint16_t, SensorBankNum>;

   void init();
   void update_data(const Data &data);
   bool is_sensor_triggered(Sensor sensor);

} // namespace marklin::sensor

namespace marklin::monitor {

   struct TrainState {
      // speed levels
      uint8_t last_lv;
      uint8_t curr_lv;
      track::Pos pos;
   };

   void init_train_pos(uint8_t train, const track::Pos &pos);
   void update_train_pos(uint8_t train);
   void calibrate_train_pos(uint8_t train, Sensor sensor);
   void update_train_speed(uint8_t train, uint8_t speed);
   void set_stop_target(uint8_t train, const track::Pos &pos);
   const TrainState &get_train_state(uint8_t train);

} // namespace marklin::monitor

namespace marklin::_ {

   void UpdateSensorData(sensor::Data sensor_data);

} // namespace marklin::_
