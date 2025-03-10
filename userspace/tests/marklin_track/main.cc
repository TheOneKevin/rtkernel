#include <marklin/track.h>

#include <cstdio>

using namespace marklin;

void main() {
   init_track(TrackType::TrackA);

   auto node1 = get_sensor_node(Sensor::B16);
   auto node2 = get_special_node(false, 8);

   Pos pos1{node1, 30};
   Pos pos2{node2, 20};
   std::vector<const TrackNode*> path;

   double dist = dijkstra(path, pos1, pos2);

   if (path.empty()) {
      std::printf("No path found\r\n");
   } else {
      for (auto node : path) {
         if (node->type == NodeType::NODE_BRANCH) {
            std::printf("%s(%d) ", node->name, (int)node->curr_dir);
         } else {
            std::printf("%s ", node->name);
         }
      }
      std::printf("\r\n");
   }
   std::printf("Distance: %f\r\n", dist);
}
