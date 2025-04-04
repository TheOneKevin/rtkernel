#include "track_graph.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "data/track_data.inc"
#include "marklin.h"
#include "rpc_wrapper/marklin.h"

namespace std {
   template <>
   struct hash<TrackGraph::Segment> {
      size_t operator()(const TrackGraph::Segment& p) const {
         auto src = std::hash<track_node const*>{}(p.first.cur_);
         auto dest = std::hash<track_node const*>{}(p.second.cur_);
         return src ^ (dest << 1);
      }
   };
} // namespace std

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
      : track_{nullptr}, sw_state_{}, seg_train_queue_{}, train_seg_queue_{} {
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
   edges.clear();

   // Go from src to dest directly with the switch state in the iterator to check
   // if dest is reachable and take in all edges in the path.
   // For any switch node in the path, we push the branch edge that is not in the
   // path to the queue and process it later.

   while (curr_node != *dest) {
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

   return iterator{&track_[idx], std::nullopt};
}

TrackGraph::RouteResult TrackGraph::dijkstra(iterator src, iterator dest, RouteOpt option) {
   if (!src) {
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

   track_node const* start_node = src.cur_;
   track_node const* end_node = dest.cur_;
   // Shortest distance from src to dest
   std::array<int, TRACK_MAX> dist{};
   // Unvisited nodes
   std::priority_queue<State, std::vector<State>, StateComparator> pqueue;
   // Default result is unreachable destination
   RouteResult result{.reverse = false, .route_it{nullptr, std::nullopt}};

   // Initialization
   dist.fill(INT32_MAX);
   switch (option) {
      case RouteOpt::NO_CONSTRAIN:
         pqueue.emplace(State{0, false, start_node, src.sw_state()});
         pqueue.emplace(State{0, true, start_node->reverse, src.sw_state()});
         break;
      case RouteOpt::NO_REVERSE:
         pqueue.emplace(State{0, false, start_node, src.sw_state()});
         break;
      case RouteOpt::FORCE_REVERSE:
         pqueue.emplace(State{0, true, start_node->reverse, src.sw_state()});
         break;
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
      if (curr.node == end_node) {
         result.reverse = curr.reverse;
         if (!curr.reverse) {
            result.route_it = iterator{start_node, curr.sw_state};
         } else {
            result.route_it = iterator{start_node->reverse, curr.sw_state};
         }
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
            pqueue.emplace(State{new_cost, curr.reverse, edge->dest, new_sw_state});
         }
      }
   }

   return result;
}

std::optional<uint8_t> TrackGraph::push_segment(uint8_t train, Segment segment, bool allow_group) {
   if (is_log_enabled(LogType::TrackReservation)) {
      user::log("Train %d try reserving [%s:%s]\r\n", train, segment.first.name(),
                segment.second.name());
   }

   SegEdges seg_edges{};
   get_segment_edges(seg_edges, segment);
   std::optional<uint8_t> result = std::nullopt;
   bool find_reserve = false;

   for (auto& queue : seg_train_queue_) {
      if (segment == queue.segment || segment.first == queue.segment.first) {
         // In these two cases, our current train enters from the same entrance
         // as the train who reserves this segment before, so our current train
         // can safely line up in the queue and we return the one in front of us.
         find_reserve = true;
         // Only try to share this segment if allow_group is true
         if (allow_group) {
            result = queue.train_queue.back();
            queue.train_queue.emplace(train);
         }
         break;
      } else if (segment.second == queue.segment.second) {
         // In this case, we are at a merge and our current train enters from a
         // different entrance. It is possible to have collision. So we cannot
         // enter this segment.
         find_reserve = true;
         // This is a fail case for both allow_group being true or false.
         break;
      }

      // Otherwise we need to check if the segment we are trying to reserve has
      // edges that are already reserved in other segments to avoid collisions.
      SegEdges curr_edges{};
      get_segment_edges(curr_edges, queue.segment);
      for (auto edge : seg_edges) {
         if (!curr_edges.contains(edge)) continue;
         find_reserve = true;
         // This is also a fail case for both allow_group being true or false.
         break;
      }
   }

   // No one is on this segment right now and we are the leader
   if (!find_reserve) {
      SegTrains new_seg_train{segment, std::queue<uint8_t>{}};
      new_seg_train.train_queue.emplace(train);
      seg_train_queue_.emplace_back(new_seg_train);
      result = train;
   }

   // Remember to update train_seg_queue_
   if (result) {
      train_seg_queue_[train].emplace(segment);
      // Safety assertion check
      assert(!allow_group && result.value() == train);
   }

   if (is_log_enabled(LogType::TrackReservation)) {
      const char* status = result ? "success" : "fail";
      user::log("Train %d reservation %s\r\n", (int)train, status);
      if (is_log_enabled(LogType::TrackGraphDetails)) {
         for (auto edge : seg_edges) {
            user::log("(%s->%s)\r\n", edge->src->name, edge->dest->name);
         }
      }
   }

   return result;
}

void TrackGraph::pop_segment(uint8_t train) {
   // Check if the train is in the queue
   auto train_it = train_seg_queue_.find(train);
   if (train_it == train_seg_queue_.end()) return;

   // Leave at least 1 segment in the queue
   SegQueue& queue = train_it->second;
   if (queue.size() == 1) return;
   Segment segment = queue.front();
   queue.pop();

   // Now remove the segment from seg_train_queue_
   for (auto seg_it = seg_train_queue_.begin(); seg_it != seg_train_queue_.end(); ++seg_it) {
      if (segment != seg_it->segment) continue;
      // The first segment for a train should also has this train to be its first train
      if (seg_it->train_queue.front() != train) {
         char buf[64];
         snprintf(buf, sizeof(buf), "train %u try to pop segment [%s:%s] when it is not the leader",
                  train, segment.first.name(), segment.second.name());
         throw std::runtime_error{buf};
      }
      seg_it->train_queue.pop();
      if (seg_it->train_queue.empty()) {
         seg_train_queue_.erase(seg_it);
      }
      break;
   }

   if (is_log_enabled(LogType::TrackReservation)) {
      user::log("Train %d released [%s:%s] \r\n", train, segment.first.name(),
                segment.second.name());
      if (is_log_enabled(LogType::TrackGraphDetails)) {
         SegEdges seg_edges{};
         get_segment_edges(seg_edges, segment);
         for (auto edge : seg_edges) {
            user::log("(%s->%s)\r\n", edge->src->name, edge->dest->name);
         }
      }
   }
}

void TrackGraph::pop_all_segments(uint8_t train) {
   auto train_it = train_seg_queue_.find(train);
   if (train_it == train_seg_queue_.end()) return;

   SegQueue& queue = train_it->second;
   std::queue<uint8_t> new_train_queue{};

   while (!queue.empty()) {
      auto segment = queue.front();
      // If we remove a train from a segment, this entire segment should be empty
      // out, otherwise we cannot guarantee the safety of segment grouping.
      std::erase_if(seg_train_queue_,
                    [segment](const SegTrains& item) { return item.segment == segment; });
      queue.pop();
   }
   train_seg_queue_.erase(train_it);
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
      throw std::runtime_error{"unreachable dest iterator (dead end)"};
   } else if (distance == -2) {
      user::log("%s to %s\r\n", name(), other.name());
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
