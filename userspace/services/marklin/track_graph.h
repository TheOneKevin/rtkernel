#pragma once

#include <stdint.h>

#include <cstdint>
#include <optional>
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
    * state to determine the prev/next node. If it is nullopt, then the global
    * track switch state will be used.
    */
   class iterator;

   /**
    * @brief
    * Describes 1 specific location on the track exactly, as an (+/-) from a node.
    * The node can be any type of node.
    */
   class Pos;

   /**
    * @brief
    * Normalization of `Pos`, where the node will be a sensor node and the offset
    * will be positive.
    */
   class NormPos;

   enum class Type { TrackA, TrackB };

public:
   static TrackGraph& inst();
   static Type track_type() { return track_type_; }
   static void set_track_type(Type type) { track_type_ = type; }

   Pos get_sensor(SensorId id, int64_t offset);
   Pos get_switch(int id, bool is_merge, SwitchState::Type dir, int64_t offset);
   Pos get_boundary(int id, bool is_exit, int64_t offset);
   void update_switch(int sw_id, SwitchState::Type type);
   iterator dijkstra(const iterator& src, const Pos& dest);

   /**
    * @brief
    * Reserves all the edges from src -> dest, including all reverse paths
    * ending at a sensor.
    */
   [[deprecated]]
   bool reserve_seg(uint8_t train, iterator src, iterator dest);
   [[deprecated]]
   void release_seg(uint8_t train, iterator src, iterator dest);

   // Try to push 1 segment
   bool try_push_segment(uint8_t train, iterator src, iterator dest);
   // Pop 1 segment
   void pop_segment(uint8_t train);

private:
   using Segments = std::unordered_set<track_edge const*>;

   TrackGraph(Type type);
   ~TrackGraph();
   TrackGraph(const TrackGraph&) = delete;
   TrackGraph& operator=(const TrackGraph&) = delete;
   void get_segments(Segments& result, iterator src, iterator dest);

private:
   static Type track_type_;
   track_node const* track_;
   SwitchState sw_state_;
   std::unordered_map<uint8_t, Segments> reserved_map_;
};

class TrackGraph::iterator {
   friend class TrackGraph;

public:
   iterator() : cur_{nullptr}, sw_state_{} {}
   iterator& operator++();
   operator bool() const { return cur_ != nullptr; }
   bool operator==(const iterator& other) const { return cur_ == other.cur_; };
   bool operator!=(const iterator& other) const { return !(*this == other); };
   track_node const* operator*() const { return cur_; }

   const char* name() const;
   SwitchState sw_state() const;
   mm_t distance_to(iterator const& other) const;
   std::optional<SensorId> to_sensor() const;

private:
   iterator(track_node const* node, std::optional<SwitchState> sw_state);

private:
   track_node const* cur_;
   std::optional<SwitchState> sw_state_;
};

class TrackGraph::Pos {
   friend class TrackGraph;

public:
   Pos(track_node const* node, int64_t offset, int direction);
   const char* name() const;
   mm_t offset() const { return offset_; }

   /**
    * @brief
    * Get the distance between this position and another position based on the
    * global track switch state.
    */
   mm_t distance_to(Pos const& other) const;

   /**
    * @brief
    * Try to transfer the current track node to a enter or sensor node that can
    * make the offset >= 0 as small as possible.
    *
    * @param sw_state The switch state to be used for normalization
    */
   NormPos normalize(std::optional<SwitchState> sw_state_op = std::nullopt) const;

private:
   track_node const* node_;
   mm_t offset_;
   int direction;
};

class TrackGraph::NormPos {
   friend class TrackGraph;

public:
   iterator it() const { return iterator{node_, sw_state_}; }
   mm_t offset() const { return offset_; }
   mm_t distance_to(NormPos const& other) const;

private:
   // Only can be initially constructed from Pos::normalize()
   NormPos(track_node const* node, mm_t offset, SwitchState sw_state);

private:
   track_node const* node_;
   mm_t offset_;
   SwitchState sw_state_;
};
