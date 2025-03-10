#include <marklin/track.h>

#include <cstdio>

using namespace marklin;

void main() {
   init_track(TrackType::TrackA);

   auto node1 = get_sensor_node(Sensor::B16);
   auto node2 = get_sensor_node(Sensor::D9);

   Pos pos1{30, SwDir::AHEAD, node1};
   Pos pos2{10, SwDir::AHEAD, node2};
   std::vector<const TrackNode*> path;

   dijkstra(path, pos1, pos2);
   for (auto node : path) {
      std::printf("%s ", node->name);
   }
   std::printf("\r\n");
}
