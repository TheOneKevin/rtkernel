#include "track_graph.h"

#include <array>
#include <cassert>
#include <optional>
#include <unordered_set>

#include "data/track_data.inc"
#include "marklin.h"
#include "rpc_wrapper/marklin.h"

TrackGraph::Type TrackGraph::track_type_{Type::TrackB};

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

// Guarantee to return non-nullptr
static track_edge const* get_edge(track_node const* node, SwitchState sw_state) {
   if (!node) {
      throw std::invalid_argument{"nullptr node"};
   }

   if (node->type != NODE_BRANCH) {
      return &node->edge[DIR_AHEAD];
   }

   auto sw_type = sw_state.get_switch_type(node->num);
   if (sw_type == SwitchState::Type::CURVED) {
      return &node->edge[DIR_CURVED];
   } else {
      return &node->edge[DIR_STRAIGHT];
   }
}

// Return nullptr if the node is an exit node
static track_node const* get_next_node(track_node const* node, SwitchState sw_state) {
   if (!node) {
      throw std::invalid_argument{"nullptr node"};
   }

   if (node->type == NODE_EXIT) {
      return nullptr;
   }

   track_edge const* edge = get_edge(node, sw_state);
   assert(edge->src && edge->dest && "invalid edge in a non-exit node");

   return edge->dest;
}

// Return -1 if the destination is unreachable by entering a dead end
// Return -2 if the destination is unreachable by looping
static mm_t dist_between(track_node const* src, track_node const* dest, SwitchState sw_state) {
   if (!src) {
      throw std::invalid_argument{"nullptr src"};
   } else if (!dest) {
      throw std::invalid_argument{"nullptr dest"};
   }

   int64_t distance = 0;
   track_node const* curr_node = src;
   track_edge const* curr_edge = nullptr;
   std::unordered_set<track_node const*> visited{};

   while (curr_node != dest) {
      if (curr_node->type == NODE_EXIT) return mm_t(-1);
      if (visited.contains(curr_node)) return mm_t(-2);

      visited.emplace(curr_node);
      curr_edge = get_edge(curr_node, sw_state);
      assert(curr_edge->src && curr_edge->dest && "invalid edge in a non-exit node");

      distance += curr_edge->dist;
      curr_node = curr_edge->dest;
   }

   return mm_t(distance);
}

//===----------------------------------------------------------------------===//
// TrackGraph methods
//===----------------------------------------------------------------------===//

TrackGraph::TrackGraph(Type type)
      : track_{nullptr}, sw_state_{}, train_seg_queue_{}, train_seg_edges_{} {
   track_node* track = new track_node[TRACK_MAX];
   switch (type) {
      case Type::TrackA:
         init_tracka(track);
         break;
      case Type::TrackB:
         init_trackb(track);
         break;
      default:
         throw std::invalid_argument{"invalid track type"};
   }
   track_ = track;
}

void TrackGraph::get_segment_edges(SegEdges& edges, Segment segment) const {
   const auto [src, dest] = segment;
   if (!src) {
      throw std::invalid_argument{"nullptr src iterator"};
   } else if (!dest) {
      throw std::invalid_argument{"nullptr dest iterator"};
   }

   track_node const* curr_node = *src;
   track_edge const* curr_edge = nullptr;
   std::queue<track_edge const*> branch_queue{};
   SwitchState sw_state = src.sw_state();

   // Go from src to dest directly with the switch state in the iterator to check
   // if dest is reachable and take in all edges in the path.
   // For any switch node in the path, we push the branch edge that is not in the
   // path to the queue and process it later.

   while (curr_node != *dest) {
      if (curr_node->type == NODE_EXIT) {
         edges.clear();
         user::log("Detect dead end\r\n");
         throw std::runtime_error{"unreachable dest iterator (dead end)"};
      }

      curr_edge = get_edge(curr_node, sw_state);
      assert(curr_edge->src && curr_edge->dest && "invalid edge in a non-exit node");

      if (edges.contains(curr_edge) || edges.contains(curr_edge->reverse)) {
         edges.clear();
         user::log("Detect loop\r\n");
         throw std::runtime_error{"unreachable dest iterator (looping)"};
      }

      // For switch nodes, record the branch edge that is not follow the switch
      // state to process later
      if (curr_node->type == NODE_BRANCH || curr_node->type == NODE_MERGE) {
         assert(curr_node->reverse && "nullptr reverse node");
         track_edge const* branch_edge = nullptr;
         track_node const* process_node =
               (curr_node->type == NODE_BRANCH) ? curr_node : curr_node->reverse;
         SwitchState::Type sw_type = sw_state.get_switch_type(process_node->num);

         if (sw_type == SwitchState::Type::CURVED) {
            branch_edge = &process_node->edge[DIR_STRAIGHT];
         } else {
            branch_edge = &process_node->edge[DIR_CURVED];
         }
         assert(branch_edge->src && branch_edge->dest && "invalid edge in a non-exit node");
         branch_queue.push(branch_edge);
      }

      edges.insert(curr_edge);
      edges.insert(curr_edge->reverse);
      curr_node = curr_edge->dest;
   }

   // We have gone through from src to dest, it's time to process the branch edges
   while (!branch_queue.empty()) {
      curr_edge = branch_queue.front();
      assert(curr_edge->src && curr_edge->dest && "invalid edge in a non-exit node");
      branch_queue.pop();

      edges.insert(curr_edge);
      // Do not reserve the reverse edge if the dest node is a merge node, otherwise
      // we will block this switch node even if it is not route to us.
      // If it does route to us, its reservation will fail because our previous
      // edge is already reserved.
      if (curr_edge->dest->type != NODE_MERGE) {
         edges.insert(curr_edge->reverse);
      }

      // Only keep trying to reserve more edges if next node is also a branch node
      if (curr_edge->dest->type != NODE_BRANCH) continue;
      for (int i = 0; i < 2; ++i) {
         track_edge const* next_edge = &curr_edge->dest->edge[i];
         assert(next_edge->src && next_edge->dest && "invalid edge in a non-exit node");
         branch_queue.push(next_edge);
      }
   }
}

TrackGraph& TrackGraph::inst() {
   static TrackGraph track_a{Type::TrackA};
   static TrackGraph track_b{Type::TrackB};
   switch (track_type()) {
      case Type::TrackA:
         return track_a;
      case Type::TrackB:
         return track_b;
      default:
         throw std::invalid_argument{"invalid track type"};
   }
}

bool TrackGraph::do_contain_merge(Segment segment) const {
   auto [src, dest] = segment;
   if (!src) {
      throw std::invalid_argument{"nullptr src iterator"};
   } else if (!dest) {
      throw std::invalid_argument{"nullptr dest iterator"};
   }

   track_node const* curr_node = src.cur_;
   track_node const* dest_node = dest.cur_;
   SwitchState sw_state = src.sw_state();
   std::unordered_set<track_node const*> visited{};
   bool result = false;

   while (curr_node != dest_node) {
      if (curr_node->type == NODE_EXIT) {
         user::log("Detect dead end\r\n");
         throw std::invalid_argument{"unreachable dest iterator (dead end)"};
      } else if (visited.contains(curr_node)) {
         user::log("Detect loop\r\n");
         throw std::invalid_argument{"unreachable dest iterator (looping)"};
      }

      if (curr_node->type == NODE_MERGE) {
         result = true;
         break;
      }
      curr_node = get_next_node(curr_node, sw_state);
   }

   return result;
}

TrackGraph::iterator TrackGraph::get_sensor(SensorId id) {
   if (id.bank < 'A' || id.bank > 'E') {
      throw std::invalid_argument{"invalid sensor bank"};
   }
   if (id.index < 1 || id.index > 16) {
      throw std::invalid_argument{"invalid sensor index"};
   }

   int idx = (id.bank - 'A') * 16 + id.index - 1;
   return iterator{&track_[idx], std::nullopt};
}

TrackGraph::iterator TrackGraph::get_boundary(int id, bool is_exit) {
   if (id < 1 || id > 10) {
      throw std::invalid_argument{"invalid boundary id"};
   }

   // skip 80 sensors and 22 switches
   int idx = 124;
   if (is_exit) idx += 1;

   if (track_type() == Type::TrackB) {
      if (id == 6 || id == 8) {
         throw std::invalid_argument{"invalid boundary id"};
      }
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

   return iterator{&track_[idx], std::nullopt};
}

TrackGraph::RouteResult TrackGraph::dijkstra(uint8_t train, RouteStart src, iterator dest) {
   if ((!src.forward) && (!src.reverse)) {
      throw std::invalid_argument{"nullptr src iterator"};
   } else if (!dest) {
      throw std::invalid_argument{"nullptr dest iterator"};
   }

   struct State {
      int cost;
      bool reverse;
      track_node const* node;
      SwitchState sw_state;
   };

   struct StateComparator {
      bool operator()(const State& a, const State& b) const { return a.cost > b.cost; }
   };

   using SwType = SwitchState::Type;

   // Shortest distance from src to dest
   std::array<int, TRACK_MAX> dist{};
   // Unvisited nodes
   std::priority_queue<State, std::vector<State>, StateComparator> pqueue;
   // Default result is unreachable destination
   RouteResult result{.reverse = false, .route_it{nullptr, std::nullopt}};

   // Initialization
   dist.fill(INT32_MAX);
   if (src.forward) {
      pqueue.emplace(State{0, false, src.forward.cur_, sw_state_});
   }
   if (src.reverse) {
      pqueue.emplace(State{0, true, src.reverse.cur_, sw_state_});
   }

   // main algorithm
   while (!pqueue.empty()) {
      State curr = pqueue.top();
      pqueue.pop();

      // The state has reached the end, skip this state
      if (!curr.node) continue;

      // We have already found a better path before, skip this state
      if (curr.cost > dist[curr.node - track_]) continue;

      // Reach the destination
      if (curr.node == dest.cur_) {
         result.reverse = curr.reverse;
         if (!curr.reverse) {
            result.route_it = iterator{src.forward.cur_, curr.sw_state};
         } else {
            result.route_it = iterator{src.reverse.cur_, curr.sw_state};
         }
         break;
      }

      // Dead end
      if (curr.node->type == NODE_EXIT) continue;

      // Collect the forward edges, only branch node has two edges
      int edge_size = (curr.node->type == NODE_BRANCH) ? 2 : 1;
      for (int i = 0; i < edge_size; ++i) {
         track_edge const* edge = &curr.node->edge[i];
         if (edge->dest->type == NODE_NONE) continue;

         int new_cost = curr.cost + edge->dist;
         int dest_idx = edge->dest - track_;
         if (new_cost >= dist[dest_idx]) continue;

         dist[dest_idx] = new_cost;
         SwitchState new_sw_state = curr.sw_state;
         // For branch we need to record where it will go
         if (curr.node->type == NODE_BRANCH) {
            SwType curr_type = (i == 0) ? SwType::STRAIGHT : SwType::CURVED;
            new_sw_state.set_switch(curr.node->num, curr_type);
         }
         pqueue.emplace(State{new_cost, curr.reverse, edge->dest, new_sw_state});
      }
   }

   return result;
}

bool TrackGraph::push_segment(uint8_t train, Segment segment) {
   SegEdges result_edges{};
   bool success = true;
   get_segment_edges(result_edges, segment);

   for (auto curr_edge : result_edges) {
      for (auto [owner, edges] : train_seg_edges_) {
         if (owner == train) continue;
         if (edges.contains(curr_edge)) {
            success = false;
            break;
         }
      }
      if (!success) break;
   }

   if (success) {
      // Fix the switch state when this segment is pushed in case it will change when
      // we pop out the segment and pop wrong edges
      segment.first = iterator{segment.first.cur_, segment.first.sw_state()};
      segment.second = iterator{segment.second.cur_, segment.second.sw_state()};

      train_seg_edges_[train].insert(result_edges.begin(), result_edges.end());
      train_seg_queue_[train].push(segment);
   }

   if (is_log_enabled(LogType::TrackReservation)) {
      user::log("[Train %d] try reserving [%s:%s]: %s\r\n", train, segment.first.name(),
                segment.second.name(), success ? "success" : "failed");
      if (is_log_enabled(LogType::TrackGraphDetails)) {
         for (auto edge : result_edges) {
            user::log("(%s->%s)\r\n", edge->src->name, edge->dest->name);
         }
      }
   }

   return success;
}

void TrackGraph::pop_segment(uint8_t train) {
   auto it = train_seg_queue_.find(train);
   if (it == train_seg_queue_.end()) return;

   // Leave at least 1 segment in the queue
   SegQueue& queue = it->second;
   if (queue.size() == 1) return;
   Segment segment = queue.front();
   SegEdges edges{};
   get_segment_edges(edges, segment);

   if (is_log_enabled(LogType::TrackReservation)) {
      user::log("[Train %d] released [%s:%s] \r\n", train, segment.first.name(),
                segment.second.name());
   }

   for (auto edge : edges) {
      train_seg_edges_[train].erase(edge);
      if (is_log_enabled(LogType::TrackReservation) && is_log_enabled(LogType::TrackGraphDetails)) {
         user::log("(%s->%s)\r\n", edge->src->name, edge->dest->name);
      }
   }

   queue.pop();
}

void TrackGraph::pop_all_segments(uint8_t train) {
   auto it = train_seg_queue_.find(train);
   if (it == train_seg_queue_.end()) return;
   train_seg_queue_[train] = SegQueue{};
   train_seg_edges_[train] = SegEdges{};
}

//===----------------------------------------------------------------------===//
// TrackGraph iterator
//===----------------------------------------------------------------------===//

TrackGraph::iterator::iterator(track_node const* node, std::optional<SwitchState> sw_state)
      : cur_{node}, sw_state_{sw_state} {
   if (node && node->type != NODE_SENSOR && node->type != NODE_ENTER && node->type != NODE_EXIT) {
      throw std::invalid_argument{"try to build an iterator from an invalid node type"};
   }
}

TrackGraph::iterator& TrackGraph::iterator::operator++() {
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }

   if (cur_->type == NODE_EXIT) {
      cur_ = nullptr;
      return *this;
   }

   track_node const* curr_node = cur_;
   SwitchState curr_sw_state = sw_state();

   while (true) {
      curr_node = get_next_node(curr_node, curr_sw_state);
      assert(curr_node && "nullptr next for a non-exit node");
      // Stop at sensor or exit node
      if (curr_node->type == NODE_SENSOR) break;
      if (curr_node->type == NODE_EXIT) break;
   }
   cur_ = curr_node;

   return *this;
}

const char* TrackGraph::iterator::name() const {
   if (!cur_) return "nil";
   return cur_->name;
}

TrackGraph::iterator::Type TrackGraph::iterator::type() const {
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }

   switch (cur_->type) {
      case NODE_ENTER:
         return Type::ENTER;
      case NODE_EXIT:
         return Type::EXIT;
      case NODE_SENSOR:
         return Type::SENSOR;
      default:
         throw std::invalid_argument{"invalid node type"};
   }
}

SwitchState TrackGraph::iterator::sw_state() const {
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }
   SwitchState result = sw_state_.value_or(inst().sw_state_);
   return result;
}

SwitchState TrackGraph::iterator::seg_sw_state(SwitchState old, Segment segment) const {
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }

   SwitchState result = old;
   SwitchState curr_sw_state = sw_state();
   track_node const* curr_node = segment.first.cur_;
   track_node const* end_node = segment.second.cur_;

   while (curr_node != end_node) {
      if (curr_node->type == NODE_EXIT) {
         throw std::runtime_error{"unreachable segment end iterator"};
      } else if (curr_node->type == NODE_BRANCH || curr_node->type == NODE_MERGE) {
         SwitchState::Type type = curr_sw_state.get_switch_type(curr_node->num);
         result.set_switch(curr_node->num, type);
      }

      curr_node = get_next_node(curr_node, curr_sw_state);
      assert(curr_node && "nullptr next for a non-exit node");
   }

   return result;
}

mm_t TrackGraph::iterator::distance_to(iterator const& other) const {
   track_node const* curr = cur_;
   track_node const* dest = other.cur_;

   if (!curr) {
      throw std::invalid_argument{"nullptr current iterator"};
   } else if (!dest) {
      throw std::invalid_argument{"nullptr other iterator"};
   }

   mm_t distance = dist_between(curr, dest, sw_state());
   if (distance == -1) {
      user::log("Detect dead end\r\n");
      throw std::runtime_error{"unreachable dest iterator (dead end)"};
   } else if (distance == -2) {
      user::log("Detect loop\r\n");
      throw std::runtime_error{"unreachable dest iterator (looping)"};
   }

   return distance;
}

TrackGraph::iterator TrackGraph::iterator::get_reverse() const {
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }
   return iterator{cur_->reverse, sw_state_};
}

std::optional<SensorId> TrackGraph::iterator::to_sensor() const {
   if (!cur_ || cur_->type != NODE_SENSOR) {
      return std::nullopt;
   }

   char bank = cur_->num / 16 + 'A';
   int index = cur_->num % 16 + 1;
   return SensorId{bank, (unsigned char)index};
}

std::optional<TrackGraph::NormPos> TrackGraph::iterator::to_norm_pos(mm_t offset) const {
   if (!cur_) {
      return std::nullopt;
   } else if (cur_->type == NODE_ENTER && offset < 0) {
      return std::nullopt;
   } else if (cur_->type == NODE_EXIT && offset > 0) {
      return std::nullopt;
   } else if (offset == 0) {
      return NormPos{cur_, offset, sw_state()};
   }

   iterator it;
   mm_t dist;
   SwitchState curr_sw = sw_state();
   if (offset >= 0) {
      goto positive;
   } else {
      goto negative;
   }

positive:
   it = *this;
   dist = offset;

   while (true) {
      iterator curr_it = it;
      iterator next_it = ++it;
      assert(next_it && "nullptr next for a non-exit iterator");

      mm_t curr_dist = curr_it.distance_to(next_it);
      mm_t new_dist = dist - curr_dist;

      if (new_dist < 0) {
         return NormPos{curr_it.cur_, dist, sw_state_};
      } else if (new_dist == 0) {
         // NormPos cannot be created from exit node, so we use prev node + dist
         if (next_it.cur_->type == NODE_EXIT) {
            return NormPos{curr_it.cur_, dist, sw_state_};
         } else {
            return NormPos{next_it.cur_, new_dist, sw_state_};
         }
      } else if (next_it.cur_->type == NODE_EXIT) {
         // dist is still > 0 and we reach the exit, so it's impossible to norm
         return std::nullopt;
      }
      dist = new_dist;
   }

negative:
   it = iterator{cur_->reverse, curr_sw};
   dist = -offset;

   while (true) {
      iterator curr_it = it;
      iterator prev_it = ++it;
      assert(prev_it && "nullptr next for a non-exit iterator");

      mm_t curr_dist = dist_between(prev_it.cur_->reverse, curr_it.cur_->reverse, curr_sw);
      // Ambiguous from the previous node to the current node
      if (curr_dist < 0) {
         return std::nullopt;
      }
      mm_t new_dist = dist - curr_dist;

      if (new_dist < 0) {
         return NormPos{prev_it.cur_->reverse, -new_dist, sw_state_};
      } else if (new_dist == 0) {
         // NormPos allows to be created from enter node, so we don't have to do the
         // same check in the positive case.
         return NormPos{prev_it.cur_->reverse, new_dist, sw_state_};
      } else if (prev_it.cur_->type == NODE_EXIT) {
         // dist is still > 0 and we reach the exit, so it's impossible to norm
         return std::nullopt;
      }
      dist = new_dist;
   }
}

//===----------------------------------------------------------------------===//
// TrackGraph normalized position
//===----------------------------------------------------------------------===//

TrackGraph::NormPos::NormPos(track_node const* node, mm_t offset,
                             std::optional<SwitchState> sw_state)
      : node_{node}, offset_{offset}, sw_state_{sw_state} {
   if (!node) {
      throw std::invalid_argument{"nullptr node"};
   }

   if (node->type != NODE_ENTER && node->type != NODE_SENSOR) {
      throw std::invalid_argument{"not an enter/exit/sensor node"};
   } else if (offset < 0) {
      throw std::invalid_argument{"offset must be >= 0"};
   }
}

const char* TrackGraph::NormPos::name() const {
   assert(node_ && "nullptr pos");
   return node_->name;
}

mm_t TrackGraph::NormPos::distance_to(NormPos const& other) const {
   mm_t it_dist = it().distance_to(other.it());
   return it_dist + other.offset_ - offset_;
}
