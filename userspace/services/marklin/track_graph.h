#pragma once

#include <stdint.h>

#include <cstdint>
#include <optional>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "rpc_wrapper/marklin.h"

struct track_node;
struct track_edge;
using rpc_wrapper::marklin::_::SensorId;
using rpc_wrapper::marklin::_::SwitchState;

enum class mm_t : int64_t {};
constexpr mm_t operator+(mm_t a, mm_t b) { return mm_t{int64_t(a) + int64_t(b)}; }
constexpr mm_t operator-(mm_t a, mm_t b) { return mm_t{int64_t(a) - int64_t(b)}; }
constexpr mm_t operator-(mm_t a) { return mm_t{-int64_t(a)}; }
constexpr bool operator>=(mm_t a, int64_t b) { return int64_t(a) >= b; }
constexpr bool operator==(mm_t a, int64_t b) { return int64_t(a) == b; }
constexpr bool operator<=(mm_t a, int64_t b) { return int64_t(a) <= b; }
constexpr bool operator>(mm_t a, int64_t b) { return int64_t(a) > b; }
constexpr bool operator<(mm_t a, int64_t b) { return int64_t(a) < b; }

/**
 * @brief
 * Holds entire track state, the connectivity information as well as all the
 * switch position settings. It encapsulates the opaque track graph structre
 * and supports querying nodes and constructing graph iterators.
 */
class TrackGraph {
public:
   enum class Type { TrackA, TrackB };
   enum class RouteOpt { NO_CONSTRAIN, NO_REVERSE, FORCE_REVERSE };

   /**
    * @brief
    * Bidirectional iterator, only iterates over sensor, entry, or exit nodes on
    * the track graph.
    *
    * Optionally contains a switch state independent of the global track switch
    * state to determine the next node. If it is nullopt, then the global track
    * switch state will be used.
    */
   class iterator;

   /**
    * @brief
    * Describe a normalized position on the track, which will always be an entry
    * or sensor node with an offset >= 0. The offset will not exceed the distance
    * to the next node.
    *
    * Optioanlly contains a switch state with the same purpose as in the iterator.
    */
   class NormPos;

   /**
    * @brief
    * Pair of two iterators, representing a segment of the track graph.
    */
   struct Segment;

   /**
    * @brief
    * Return type for dijkstra routing
    */
   struct RouteResult;

public:
   static TrackGraph& inst();
   static Type track_type() { return track_type_; }
   static void set_track_type(Type type) { track_type_ = type; }

   void update_switch(SwitchState sw_state) { sw_state_ = sw_state; }
   SwitchState sw_state() const { return sw_state_; }

   iterator get_sensor(SensorId id);
   iterator get_boundary(int id, bool is_exit);
   RouteResult dijkstra(iterator src, iterator dest, RouteOpt option = RouteOpt::NO_REVERSE);

   /**
    * @brief
    * Try to push the segment into the train's queue and push the train to the
    * segment's queue
    *
    * @return
    * Return the leader of the segment (could be the train itself) if succeed.
    *
    * If allow_group is false, the return train should be always the same as
    * the input train if succeed
    */
   std::optional<uint8_t> push_segment(uint8_t train, Segment segment, bool allow_group = false);

   /**
    * @brief
    * Pop the segment from the train's queue and remove the train from the segment's
    * queue. Each train will remain at least one segment.
    */
   void pop_segment(uint8_t train);

   /**
    * @brief
    * Release all the segments of a train.
    *
    * @param train
    */
   void pop_all_segments(uint8_t train);

private:
   struct SegTrains;
   using SegQueue = std::queue<Segment>;
   using SegEdges = std::unordered_set<track_edge const*>;

   TrackGraph(Type type);
   ~TrackGraph();
   TrackGraph(const TrackGraph&) = delete;
   TrackGraph& operator=(const TrackGraph&) = delete;
   void get_segment_edges(SegEdges& edges, Segment segment) const;

private:
   static Type track_type_;
   track_node const* track_;
   SwitchState sw_state_;

   std::vector<SegTrains> seg_train_queue_;
   std::unordered_map<uint8_t, SegQueue> train_seg_queue_;
};

class TrackGraph::iterator {
   friend class TrackGraph;
   friend class std::hash<TrackGraph::Segment>;

public:
   enum class Type { ENTER, EXIT, SENSOR };

   iterator() : cur_{nullptr}, sw_state_{} {}
   iterator(iterator const& other, std::optional<SwitchState> sw)
         : cur_{other.cur_}, sw_state_{sw} {}
   iterator& operator++();
   operator bool() const { return cur_ != nullptr; }
   bool operator==(const iterator& other) const { return cur_ == other.cur_; };
   bool operator!=(const iterator& other) const { return !(*this == other); };
   track_node const* operator*() const { return cur_; }

   const char* name() const;
   Type type() const;
   SwitchState sw_state() const;
   SwitchState seg_sw_state(SwitchState old, Segment segment) const;
   mm_t distance_to(iterator const& other) const;
   iterator get_reverse() const;

   std::optional<SensorId> to_sensor() const;
   std::optional<NormPos> to_norm_pos(mm_t offset) const;

private:
   iterator(track_node const* node, std::optional<SwitchState> sw_state);

private:
   track_node const* cur_;
   std::optional<SwitchState> sw_state_;
};

class TrackGraph::NormPos {
   friend class TrackGraph;

public:
   const char* name() const;
   iterator it() const { return iterator{node_, sw_state_}; }
   mm_t offset() const { return offset_; }
   mm_t distance_to(NormPos const& other) const;

private:
   // Only can be constructed from iterator
   NormPos(track_node const* node, mm_t offset, std::optional<SwitchState> sw_state);

private:
   track_node const* node_;
   mm_t offset_;
   std::optional<SwitchState> sw_state_;
};

struct TrackGraph::Segment {
   iterator first;
   iterator second;

   Segment() : first{}, second{} {}
   Segment(iterator start, iterator end) : first{start}, second{end} {
      if (!start) {
         throw std::invalid_argument{"nullptr start iterator"};
      } else if (!end) {
         throw std::invalid_argument{"nullptr end iterator"};
      } else if (++start != end) {
         throw std::invalid_argument{"start and end are not consecutive"};
      }
   }
   bool operator==(const Segment& other) const {
      return first == other.first && second == other.second;
   }
   bool operator!=(const Segment& other) const {
      // Same first or second are also considered as same segment
      return first != other.first && second != other.second;
   }
};

struct TrackGraph::SegTrains {
   Segment segment;
   std::queue<uint8_t> train_queue;
};

struct TrackGraph::RouteResult {
   bool reverse;
   iterator route_it;
};
