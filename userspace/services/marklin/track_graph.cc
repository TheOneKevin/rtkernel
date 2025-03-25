#include "track_graph.h"

#include <array>
#include <cassert>
#include <cstring>

#include "data/track_data.inc"
#include "marklin.h"
#include "rpc_wrapper/marklin.h"

TrackGraph::Type TrackGraph::track_type_{Type::TrackA};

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

// Return nullptr if the node is an enter node
static track_node const* get_prev_node(track_node const* node, SwitchState sw_state) {
   if (!node) {
      throw std::invalid_argument{"nullptr node"};
   }

   if (node->type == NODE_ENTER) {
      return nullptr;
   }

   track_node const* reverse = node->reverse;
   assert(reverse && "nullptr reverse node");
   track_node const* prev_reverse = get_next_node(reverse, sw_state);
   assert(prev_reverse && "nullptr prev reverse node");
   track_node const* prev = prev_reverse->reverse;
   assert(prev && "nullptr reverse of prev reverse node");

   return prev;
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
   std::array<bool, 22> visited_switches{}; // 22 switches
   visited_switches.fill(false);

   while (std::strcmp(curr_node->name, dest->name) != 0) {
      if (curr_node->type == NODE_BRANCH || curr_node->type == NODE_MERGE) {
         int idx = curr_node->num - 1;
         if (curr_node->num > 18) idx = curr_node->num - 0x99 + 18;
         if (visited_switches[idx]) {
            return mm_t(-2);
         }
         visited_switches[idx] = true;
      } else if (curr_node->type == NODE_EXIT) {
         return mm_t(-1);
      }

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
   } else if (src.sw_state().value() != dest.sw_state().value()) {
      throw std::invalid_argument{"switch state mismatch"};
   }

   track_node const* curr_node = *src;
   track_edge const* curr_edge = nullptr;
   std::queue<track_edge const*> branch_queue{};
   SwitchState sw_state = src.sw_state();

   // Go from src to dest directly with the switch state in the iterator to check
   // if dest is reachable and take in all edges in the path.
   // For any switch node in the path, we push the branch edge that is not in the
   // path to the queue and process it later.

   while (std::strcmp(curr_node->name, dest.cur_->name) != 0) {
      if (curr_node->type == NODE_EXIT) {
         edges.clear();
         throw std::runtime_error{"unreachable dest iterator (dead end)"};
      }

      curr_edge = get_edge(curr_node, sw_state);
      assert(curr_edge->src && curr_edge->dest && "invalid edge in a non-exit node");

      if (edges.contains(curr_edge) || edges.contains(curr_edge->reverse)) {
         edges.clear();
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

TrackGraph::Pos TrackGraph::get_sensor(SensorId id, int64_t offset) {
   if (id.bank < 'A' || id.bank > 'E') {
      throw std::invalid_argument{"invalid sensor bank"};
   }
   if (id.index < 1 || id.index > 16) {
      throw std::invalid_argument{"invalid sensor index"};
   }

   int idx = (id.bank - 'A') * 16 + id.index - 1;
   return Pos{&track_[idx], offset, DIR_AHEAD};
}

TrackGraph::Pos TrackGraph::get_switch(int id, bool is_merge, SwitchState::Type dir,
                                       int64_t offset) {
   // skip 80 sensors
   int idx = 80;
   if (is_merge) idx += 1;

   if (id >= 1 && id <= 18) {
      idx += (id - 1) * 2;
   } else if (id >= 0x99 && id <= 0x9C) {
      idx += (id - 0x99 + 18) * 2;
   } else {
      throw std::invalid_argument{"invalid switch id"};
   }

   int direction = (dir == SwitchState::Type::CURVED) ? DIR_CURVED : DIR_STRAIGHT;
   return Pos{&track_[idx], offset, direction};
}

TrackGraph::Pos TrackGraph::get_boundary(int id, bool is_exit, int64_t offset) {
   if (id < 1 || id > 10) {
      throw std::invalid_argument{"invalid boundary id"};
   } else if (!is_exit && offset < 0) {
      throw std::invalid_argument{"enter node offset must be >= 0"};
   } else if (is_exit && offset > 0) {
      throw std::invalid_argument{"exit node offset must be <= 0"};
   }

   // skip 80 sensors and 22 switches
   int idx = 124;
   if (is_exit) idx += 1;

   if (track_type() == Type::TrackA) {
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

   return Pos{&track_[idx], offset, DIR_AHEAD};
}

TrackGraph::iterator TrackGraph::dijkstra(const iterator& src, const Pos& dest) {
   struct State {
      int cost;
      track_node const* node;
      SwitchState sw_state;
   };

   struct StateComparator {
      bool operator()(const State& a, const State& b) const { return a.cost > b.cost; }
   };

   track_node const* start_node = src.cur_;
   track_node const* end_node = dest.node_;
   std::optional<SwitchState> result_sw_state = std::nullopt;

   if (!start_node) {
      throw std::invalid_argument{"nullptr src iterator"};
   } else if (!end_node) {
      throw std::invalid_argument{"nullptr dest pos"};
   }

   // Shortest distance from src to dest
   std::array<int, TRACK_MAX> dist{};
   // Unvisited nodes
   std::priority_queue<State, std::vector<State>, StateComparator> pqueue;

   // Initialization
   dist.fill(INT32_MAX);
   pqueue.emplace(State{0, start_node, src.sw_state()});

   // main algorithm
   while (!pqueue.empty()) {
      State curr = pqueue.top();
      pqueue.pop();

      // The state has reached the end, skip this state
      if (!curr.node) continue;

      // We have already found a better path before, skip this state
      if (curr.cost > dist[curr.node - track_]) continue;

      // Reach the destination
      if (curr.node == end_node) {
         result_sw_state = curr.sw_state;
         break;
      }

      // Collect the forward edges, only branch node has two edges
      int edge_size = (curr.node->type == NODE_BRANCH) ? 2 : 1;
      for (int i = 0; i < edge_size; ++i) {
         track_edge const* edge = &curr.node->edge[i];
         if (!edge->dest) continue;

         int new_cost = curr.cost + edge->dist;
         int dest_idx = edge->dest - track_;
         if (new_cost < dist[dest_idx]) {
            dist[dest_idx] = new_cost;
            SwitchState new_sw_state = curr.sw_state;
            // Only branch node will change the switch state
            if (curr.node->type == NODE_BRANCH) {
               SwitchState::Type curr_type =
                     (i == 0) ? SwitchState::Type::STRAIGHT : SwitchState::Type::CURVED;
               new_sw_state.set_switch(curr.node->num, curr_type);
            }
            pqueue.emplace(State{new_cost, edge->dest, new_sw_state});
         }
      }

      // FIXME(frank): reverse edge is not considered
   }

   // Unreachable destination
   if (!result_sw_state) {
      return iterator{nullptr, std::nullopt};
   }

   return {src.cur_, result_sw_state};
}

bool TrackGraph::push_segment(uint8_t train, Segment segment) {
   SegEdges result_edges{};
   get_segment_edges(result_edges, segment);

   for (auto curr_edge : result_edges) {
      for (auto [owner, edges] : train_seg_edges_) {
         if (owner == train) continue;
         if (edges.contains(curr_edge)) return false;
      }
   }

   train_seg_edges_[train].insert(result_edges.begin(), result_edges.end());
   train_seg_queue_[train].push(segment);

   if (is_log_enabled(LogType::TrackReservation)) {
      user::log("Train %d reserved [%s:%s]: \r\n", train, segment.first.name(),
                segment.second.name());
      for (auto edge : result_edges) {
         user::log("(%s->%s)\r\n", edge->src->name, edge->dest->name);
      }
   }

   return true;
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
      user::log("Train %d released [%s:%s]: \r\n", train, segment.first.name(),
                segment.second.name());
      for (auto edge : edges) {
         train_seg_edges_[train].erase(edge);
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
   if (node->type != NODE_SENSOR && node->type != NODE_ENTER && node->type != NODE_EXIT) {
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
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }
   return cur_->name;
}

SwitchState TrackGraph::iterator::sw_state() const {
   if (!cur_) {
      throw std::invalid_argument{"nullptr iterator"};
   }
   SwitchState result = sw_state_.value_or(inst().sw_state_);
   return result;
}

SwitchState TrackGraph::iterator::sw_state_in_segment(Segment segment, SwitchState old) const {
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
         int sw_id = SwitchState::get_switch_for_bit_pos(curr_node->num);
         SwitchState::Type type = curr_sw_state.get_switch_type(sw_id);
         result.set_switch(sw_id, type);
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
   } else if (sw_state().value() != other.sw_state().value()) {
      throw std::invalid_argument{"switch state mismatch"};
   }

   mm_t distance = dist_between(curr, dest, sw_state());
   if (distance == -1) {
      throw std::runtime_error{"unreachable dest iterator (dead end)"};
   } else if (distance == -2) {
      throw std::runtime_error{"unreachable dest iterator (looping)"};
   }

   return distance;
}

std::optional<SensorId> TrackGraph::iterator::to_sensor() const {
   if (!cur_ || cur_->type != NODE_SENSOR) {
      return std::nullopt;
   }

   char bank = cur_->num / 16 + 'A';
   int index = cur_->num % 16 + 1;
   return SensorId{bank, (unsigned char)index};
}

//===----------------------------------------------------------------------===//
// TrackGraph position
//===----------------------------------------------------------------------===//

TrackGraph::Pos::Pos(track_node const* node, int64_t offset, int direction)
      : node_{node}, offset_{offset}, direction{direction} {
   if (!node) {
      throw std::invalid_argument{"nullptr node"};
   }

   if (node->type == NODE_ENTER && offset < 0) {
      throw std::invalid_argument{"enter node offset must be >= 0"};
   } else if (node->type == NODE_EXIT && offset > 0) {
      throw std::invalid_argument{"exit node offset must be <= 0"};
   }

   if (offset >= 0 && offset >= node->edge[direction].dist) {
      throw std::invalid_argument{"offset >= out-edge distance"};
   } else if (offset < 0 && -offset >= node->reverse->edge[direction].dist) {
      throw std::invalid_argument{"offset < in-edge distance"};
   }
}

const char* TrackGraph::Pos::name() const {
   assert(node_ && "nullptr pos");
   return node_->name;
}

mm_t TrackGraph::Pos::distance_to(Pos const& other) const {
   assert(node_ && "nullptr current pos");
   assert(other.node_ && "nullptr other pos");

   SwitchState track_sw_state = inst().sw_state_;
   // If the current node is a branch node and the offset > 0, this Pos is already
   // in front of this switch. We need to set the switch state with current Pos
   // direction to avoid `dist_between` goes to another direction.
   // NOTE: This switch state set is only for distance calculation, it should not
   // affect the global switch state.
   if (node_->type == NODE_BRANCH && offset_ > 0) {
      SwitchState::Type type =
            (direction == DIR_CURVED) ? SwitchState::Type::CURVED : SwitchState::Type::STRAIGHT;
      track_sw_state.set_switch(node_->num, type);
   }

   mm_t node_dist = dist_between(node_, other.node_, track_sw_state);
   if (node_dist == -1) {
      throw std::runtime_error{"unreachable dest iterator (dead end)"};
   } else if (node_dist == -2) {
      throw std::runtime_error{"unreachable dest iterator (looping)"};
   }

   return node_dist + other.offset_ - offset_;
}

TrackGraph::NormPos TrackGraph::Pos::normalize(std::optional<SwitchState> sw_state_op) const {
   assert(node_ && "nullptr pos");
   mm_t offset = offset_;
   track_node const* curr_node = node_;
   track_node const* new_node = nullptr;
   SwitchState sw_state = sw_state_op.value_or(inst().sw_state_);

   if (node_->type == NODE_ENTER && offset_ >= 0) {
      return NormPos{node_, offset_, sw_state_op};
   } else if (node_->type == NODE_SENSOR && offset_ >= 0) {
      return NormPos{node_, offset_, sw_state_op};
   }

   while (curr_node->type != NODE_SENSOR || offset < 0) {
      if (curr_node->type == NODE_ENTER) {
         assert(offset < 0 && "???how this happens, need to check constructor???");
         break;
      }

      new_node = get_prev_node(curr_node, sw_state);
      assert(new_node && "nullptr prev for a non-enter node");
      mm_t dist = dist_between(new_node, curr_node, sw_state);
      if (dist < 0) {
         throw std::runtime_error{"try to normalize an unreachable position"};
      }

      offset = offset + dist;
      curr_node = new_node;
   }

   return NormPos{curr_node, offset, sw_state_op};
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

   if (node->type == NODE_ENTER || node->type == NODE_SENSOR) {
      if (offset < 0) {
         throw std::invalid_argument{"negative offset"};
      }
   } else {
      throw std::invalid_argument{"not an enter/sensor node"};
   }
}

mm_t TrackGraph::NormPos::distance_to(NormPos const& other) const {
   mm_t it_dist = it().distance_to(other.it());
   return it_dist + other.offset_ - offset_;
}

// clang-format off
std::optional<TrackGraph::NormPos>
TrackGraph::NormPos::add_offset(mm_t offset, iterator from) const {
   // clang-format on
   if (offset == 0) {
      return NormPos{node_, offset_, sw_state_};
   }

   SwitchState sw_state = sw_state_.value_or(inst().sw_state_);
   if (sw_state.value() != from.sw_state().value()) {
      throw std::invalid_argument{"switch state mismatch"};
   }

   if (offset > 0) {
      // TODO(frank): fix when offset > 0
      throw std::runtime_error{"offset > 0 not implemented"};

      mm_t new_offset = offset_ + offset;
      track_node const* curr_node = node_;
      track_node const* new_node = nullptr;
      track_node const* last_sensor_node = nullptr;
      mm_t last_sensor_offset = mm_t{0};

      while (curr_node->type != NODE_SENSOR || new_offset > 0) {
         if (curr_node->type == NODE_EXIT) {
            if (new_offset > 0) return std::nullopt;
            break;
         }

         if (curr_node->type == NODE_SENSOR) {
            last_sensor_node = curr_node;
            last_sensor_offset = new_offset;
         }

         new_node = get_next_node(curr_node, sw_state);
         assert(new_node && "nullptr next for a non-exit node");
         mm_t dist = dist_between(curr_node, new_node, sw_state);
         assert(dist >= 0 && "???need to check get_next_node or dist_between???");

         new_offset = new_offset - dist;
         curr_node = new_node;
      }

      return NormPos{curr_node, new_offset, sw_state_};
   }

   // offset < 0
   mm_t dist = from.distance_to(it());
   dist = dist + offset;

   while (true) {
      iterator curr_it = from;
      iterator next_it = ++from;
      if (!next_it) return std::nullopt;
      mm_t curr_dist = curr_it.distance_to(next_it);

      if (dist - curr_dist < 0) {
         return NormPos{curr_it.cur_, dist, sw_state_};
      }
      dist = dist - curr_dist;
   }
}
