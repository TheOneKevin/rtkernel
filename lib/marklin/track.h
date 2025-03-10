#pragma once

#include <user/rpc.h>

#include <cstdint>
#include <vector>

namespace marklin {

   struct TrackNode;
   enum class TrackType { TrackA, TrackB, UNKOWN };
   enum class SwDir { AHEAD = 0, STRAIGHT = 0, CURVED = 1 };

   enum class NodeType {
      NODE_NONE,
      NODE_SENSOR,
      NODE_BRANCH,
      NODE_MERGE,
      NODE_ENTER,
      NODE_EXIT,
   };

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

   struct TrackEdge {
      // in millimetres
      int distance;
      TrackNode *src;
      TrackNode *dest;
      TrackEdge *reverse;

      TrackEdge();
   };

   struct TrackNode {
      // Sensor or switch number
      int num;
      const char *name;
      NodeType type;
      // Same location, but opposite direction
      // Sensor: e.g. E7(->) vs E8(<-)
      // Switch: NODE_BRANCH vs NODE_MERGE
      // Other: NODE_ENTER vs NODE_EXIT
      TrackNode *reverse;
      TrackEdge edge[2];
      // Set by cmds (used by NODE_BRANCH only)
      // Show the current direction on track
      SwDir curr_dir;

      TrackNode();
   };

   struct Pos {
      const TrackNode *node;
      int offset;
   };

   void init_track(TrackType type);
   TrackType current_track();
   Sensor get_sensor(uint8_t bank, uint8_t idx);

   const TrackNode *get_sensor_node(Sensor sensor);
   const TrackNode *get_switch_node(uint8_t sw, bool is_merge);
   const TrackNode *get_special_node(bool is_entry, int id);

   void update_switch(uint8_t sw, bool is_straight);
   int get_curr_distance(const TrackNode *src, const TrackNode *dest);
   double dijkstra(std::vector<const TrackNode *> &path, const Pos &src, const Pos &dest);

} // namespace marklin
