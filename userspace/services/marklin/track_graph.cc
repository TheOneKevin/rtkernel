#include "track_graph.h"

#include <cstring>
#include <queue>

#include "data/track_data.inc"
#include "rpc_wrapper/marklin.h"

TrackGraph::Type TrackGraph::track_type_{Type::TrackA};

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static track_edge const* get_curr_edge(track_node const* node, SwitchState sw_state) {
   if (!node) {
      throw std::invalid_argument{"nullptr node"};
   }

   if (node->type != NODE_BRANCH) {
      return &node->edge[DIR_AHEAD];
   }

   static TrackGraph& graph = TrackGraph::inst();
   if (sw_state.get_switch_type(node->num) == SwitchState::Type::CURVED) {
      return &node->edge[DIR_CURVED];
   } else {
      return &node->edge[DIR_STRAIGHT];
   }
}

//===----------------------------------------------------------------------===//
// Private TrackGraph methods
//===----------------------------------------------------------------------===//

TrackGraph::TrackGraph(Type type) : track_{nullptr}, sw_state_{} {
   track_node* track = new track_node[TRACK_MAX];
   switch (type) {
      case Type::TrackA:
         init_tracka(track);
         break;
      case Type::TrackB:
         init_trackb(track);
         break;
      default:
         throw std::invalid_argument{"Invalid track type"};
   }
   track_ = track;
}

//===----------------------------------------------------------------------===//
// Public TrackGraph methods
//===----------------------------------------------------------------------===//

TrackGraph& TrackGraph::inst() {
   static TrackGraph track_a{Type::TrackA};
   static TrackGraph track_b{Type::TrackB};
   switch (track_type()) {
      case Type::TrackA:
         return track_a;
      case Type::TrackB:
         return track_b;
      default:
         throw std::invalid_argument{"Invalid track type"};
   }
}

const char* TrackGraph::get_node_name(iterator it) {
   if (!it.cur_) {
      throw std::invalid_argument{"nullptr node"};
   }
   return (*it)->name;
}

track_node const* TrackGraph::get_sensor(SensorId id) {
   if (id.bank < 'A' || id.bank > 'E') {
      throw std::invalid_argument{"Invalid bank"};
   }
   if (id.index < 1 || id.index > 16) {
      throw std::invalid_argument{"Invalid index"};
   }

   int idx = (id.bank - 'A') * 16 + id.index - 1;
   return &track_[idx];
}

track_node const* TrackGraph::get_switch(int id, bool is_merge) {
   if (id < 1 || id > 22) {
      throw std::invalid_argument{"Invalid switch id"};
   }

   // skip 80 sensors
   int idx = 80;
   if (is_merge) idx += 1;

   if (id < 0x99) {
      idx += (id - 1) * 2;
   } else {
      idx += (id - 0x99 + 18) * 2;
   }

   return &track_[idx];
}

track_node const* TrackGraph::get_boundary(int id, bool is_exit) {
   if (id < 1 || id > 10) return nullptr;

   // skip 80 sensors and 22 switches
   int idx = 124;
   if (is_exit) idx += 1;

   if (track_type() == Type::TrackA) {
      if (id == 6 || id == 8) return nullptr;
      if (id < 6) {
         idx += (id - 1) * 2;
      } else if (id == 7) {
         idx += 10;
      } else if (id == 9) {
         idx += 12;
      } else {
         idx += 14;
      }
   } else {
      idx += (id - 1) * 2;
   }

   return &track_[idx];
}

int TrackGraph::get_curr_dist(track_node const* src, track_node const* dest) {
   if (!src) {
      throw std::invalid_argument{"nullptr src"};
   } else if (!dest) {
      throw std::invalid_argument{"nullptr dest"};
   }

   int distance = 0;
   track_node const* curr = src;

   while (std::strcmp(curr->name, dest->name) != 0) {
      if (curr->type == NODE_EXIT) {
         return -1;
      }

      track_edge const* curr_edge = get_curr_edge(curr, sw_state_);
      distance += curr_edge->dist;
      curr = curr_edge->dest;
   }

   return distance;
}

TrackGraph::iterator TrackGraph::dijkstra(const Pos& src, const Pos& dest) {
   struct State {
      int cost;
      State* prev;
      iterator node_it;
   };

   struct StateComparator {
      bool operator()(const State* a, const State* b) const { return a->cost > b->cost; }
   };

   TrackGraph::iterator result_it{};
   track_node const* start_node = *src.it();
   track_node const* end_node = *dest.it();

   // Shortest distance from src to dest
   std::vector<int> dist(TRACK_MAX, INT32_MAX);
   // Unvisited nodes
   std::priority_queue<State*, std::vector<State*>, StateComparator> pqueue;
   // Initialize the start state
   pqueue.emplace(new State{0, nullptr, {start_node, sw_state_}});

   // main algorithm
   while (!pqueue.empty()) {
      State* curr = pqueue.top();
      track_node const* curr_node = *curr->node_it;
      pqueue.pop();

      // We have already found a better path before, skip this state
      if (curr->cost > dist[curr_node - track_]) {
         delete curr;
         continue;
      }

      // Reach the destination
      if (curr_node == end_node) {
         // Result it should start from the start node with all switch states
         // stored in the current iterator
         result_it = {start_node, curr->node_it.get_switch_state()};
         delete curr;
         break;
      }

      // Collect all possible edges
      // Only Branch node has two edges
      int edge_size = (curr_node->type == NODE_BRANCH) ? 2 : 1;
      for (int i = 0; i < edge_size; ++i) {
         track_edge const* edge = &curr_node->edge[i];
         if (!edge->dest) continue;

         int new_cost = curr->cost + edge->dist;
         int dest_idx = edge->dest - track_;
         if (new_cost < dist[dest_idx]) {
            dist[dest_idx] = new_cost;
            iterator new_it = {edge->dest, curr->node_it.get_switch_state() };
            // Only branch node will change the switch state
            if (curr_node->type == NODE_BRANCH) {
               SwitchState::Type curr_type =
                     (i == 0) ? SwitchState::Type::STRAIGHT : SwitchState::Type::CURVED;
               new_it.get_switch_state().set_switch(curr_node->num, curr_type);
            }
            pqueue.emplace(new State{new_cost, curr, new_it});
         }
      }
   }

   // clean up
   while (!pqueue.empty()) {
      delete pqueue.top();
      pqueue.pop();
   }

   return result_it;
}

//===----------------------------------------------------------------------===//
// TrackGraph iterator
//===----------------------------------------------------------------------===//

TrackGraph::iterator& TrackGraph::iterator::operator++() {
   if (!cur_) {
      throw std::invalid_argument{"nullptr node"};
   }
   track_edge const* edge = get_curr_edge(cur_, get_switch_state());
   cur_ = edge->dest;
   return *this;
}

TrackGraph::iterator& TrackGraph::iterator::operator--() {
   if (!cur_) {
      throw std::invalid_argument{"nullptr node"};
   }
   track_node const* reverse = cur_->reverse;
   track_node const* prev_reverse = get_curr_edge(reverse, get_switch_state())->dest;
   cur_ = prev_reverse->reverse;
   return *this;
}

//===----------------------------------------------------------------------===//
// TrackGraph position
//===----------------------------------------------------------------------===//

TrackGraph::iterator TrackGraph::Pos::it() const {
   TrackGraph& track = TrackGraph::inst();
   if(normal_sw_ != std::nullopt) {
      if(track.sw_state_.value() != normal_sw_->value()) {
         throw std::runtime_error{""};
      }
   }
   return TrackGraph::iterator{node_, std::nullopt};
}
