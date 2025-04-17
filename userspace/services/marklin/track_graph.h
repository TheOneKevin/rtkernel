#pragma once

#include <stdint.h>

#include <cstdint>
#include <optional>
#include <queue>
#include <unordered_map>
#include <unordered_set>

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
    * Describe a route start point, which is a pair of iterators. The first
    * iterator is the forward direction, and the second iterator is the reverse
    * direction. Both could be nullptr, but at least one of them must be valid.
    */
   struct RouteStart;

   /**
    * @brief 
    * Return type for dijkstra routing
    */
   struct RouteResult;

   enum class Type { TrackA, TrackB };
   using Segment = std::pair<iterator, iterator>;

public:
   static TrackGraph& inst();
   static Type track_type() { return track_type_; }
   static void set_track_type(Type type) { track_type_ = type; }

   SwitchState sw_state() const { return sw_state_; }
   void update_switch(SwitchState sw_state) { sw_state_ = sw_state; }
   bool do_contain_merge(Segment segment) const;

   iterator get_sensor(SensorId id);
   iterator get_boundary(int id, bool is_exit);
   RouteResult dijkstra(uint8_t train, RouteStart src, iterator dest);

   /**
    * @brief
    * Try to push the given segment to the trian's reservation queue.
    *
    * @return false if any edges in the segment is already reserved by another train
    */
   bool push_segment(uint8_t train, Segment segment);

   /**
    * @brief
    * Pop one segment from the train's reservation queue.
    *
    * @note Will leave at least 1 segment in the queue for the train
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
   std::unordered_map<uint8_t, SegQueue> train_seg_queue_;
   std::unordered_map<uint8_t, SegEdges> train_seg_edges_;
};

class TrackGraph::iterator {
   friend class TrackGraph;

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

struct TrackGraph::RouteStart {
   iterator forward;
   iterator reverse;
};

struct TrackGraph::RouteResult {
   bool reverse;
   iterator route_it;
};
