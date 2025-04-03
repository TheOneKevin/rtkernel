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
   enum class Type { TrackA, TrackB };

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
    * Construct with two consecutive iterators or empty, otherwise throw exception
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
   RouteResult dijkstra(iterator src, iterator dest);

   /**
    * @brief
    * Try to push the all segments from src to dest to the trian's reservation queue.
    *
    * @return false if any edges in this range are already reserved by another train
    */
   bool push_segments(uint8_t train, iterator src, iterator dest);

   /**
    * @brief
    * Pop one segment from the train's reservation queue.
    *
    * @note Will leave at least 1 segment in the queue for the train
    */
   void pop_segment(uint8_t train);

   // DEBUG ONLY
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
   std::unordered_map<uint8_t, SegQueue> train_seg_queues_;
   std::unordered_map<uint8_t, SegEdges> train_seg_edges_;
};

class TrackGraph::iterator {
   friend class TrackGraph;

public:
   enum class Type { ENTER, EXIT, SENSOR };

   iterator() : cur_{nullptr}, sw_state_{} {}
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
   void update_sw_state(SwitchState sw_state) { sw_state_ = sw_state; }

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
   explicit Segment(iterator it) : first{it}, second{} {
      if (!it) throw std::invalid_argument{"nullptr iterator"};
      second = ++it;
      // it is an exit node
      if (!second) second = first;
   }
   Segment(iterator first, iterator second) : first{first}, second{second} {
      if (!first) {
         throw std::invalid_argument{"nullptr first iterator"};
      } else if (!second) {
         throw std::invalid_argument{"nullptr second iterator"};
      } else if (++first != second) {
         throw std::invalid_argument{"iterators are not consecutive"};
      }
   }
   bool operator==(const Segment& other) const {
      return first == other.first && second == other.second;
   }
   bool operator!=(const Segment& other) const { return !(*this == other); }
};

struct TrackGraph::RouteResult {
   bool reverse;
   iterator route_it;
};
