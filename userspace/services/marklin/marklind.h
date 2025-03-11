#pragma once

#include <array>
#include <cstdint>
#include <cxx/source_location.h>
#include <vector>

namespace marklin {

   // clang-format off
   // Corresponds to the sensor idx in the track
   enum class Sensor {
      A1, A2, A3, A4, A5, A6, A7, A8, A9, A10, A11, A12, A13, A14, A15, A16,
      B1, B2, B3, B4, B5, B6, B7, B8, B9, B10, B11, B12, B13, B14, B15, B16,
      C1, C2, C3, C4, C5, C6, C7, C8, C9, C10, C11, C12, C13, C14, C15, C16,
      D1, D2, D3, D4, D5, D6, D7, D8, D9, D10, D11, D12, D13, D14, D15, D16,
      E1, E2, E3, E4, E5, E6, E7, E8, E9, E10, E11, E12, E13, E14, E15, E16,
      UNKNOWN,
   };
   // clang-format on

   void sensor_data_main();

} // namespace marklin

namespace marklin::track {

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

   const Node* get_prev_node(const Node* node);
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
   void update_data(const Data& data);
   bool is_sensor_triggered(Sensor sensor);

} // namespace marklin::sensor

namespace marklin::monitor {

   struct TrainState {
      // speed levels
      uint8_t last_lv;
      uint8_t curr_lv;
      track::Pos pos;
   };

   void init_train_pos(uint8_t train, const track::Pos& pos);
   void update_train_pos(uint8_t train);
   void update_train_speed(uint8_t train, uint8_t speed);
   void train_clibration(uint8_t train, Sensor sensor);
   void set_stop_target(uint8_t train, const track::Pos& pos);
   const TrainState &get_train_state(uint8_t train);

} // namespace marklin::monitor

namespace marklin::_ {

   void UpdateSensorData(sensor::Data sensor_data);

} // namespace marklin::_
