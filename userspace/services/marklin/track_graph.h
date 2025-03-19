#pragma once

#include <stdint.h>

#include <unordered_set>

#include "rpc_wrapper/marklin.h"

struct track_node;
struct track_edge;
using rpc_wrapper::marklin::_::SensorId;
using rpc_wrapper::marklin::_::SwitchState;

/**
 * @brief
 * Holds entire track state, the connectivity information as well as all the
 * switch position settings. It encapsulates the opaque track graph structre
 * and supports querying nodes and constructing graph iterators.
 */
class TrackGraph {
public:
   struct iterator;
   struct Pos;
   enum class Type { TrackA, TrackB };

public:
   static TrackGraph& inst();
   static Type track_type() { return track_type_; }
   static void set_track_type(Type type) { track_type_ = type; }
   static const char* get_node_name(iterator it); // Debug-only

   track_node const* get_sensor(SensorId id);
   track_node const* get_switch(int id, bool is_merge);
   track_node const* get_boundary(int id, bool is_exit);

   int get_curr_dist(track_node const* src, track_node const* dest);
   iterator dijkstra(const Pos& src, const Pos& dest);

   bool reserve_seg(track_node const* src, track_node const* dest);
   void release_seg(track_node const* src, track_node const* dest);

private:
   static Type track_type_;
   track_node const* track_;
   SwitchState sw_state_;
   // track_node for reserve_segs_ should be sensor node only
   // std::unordered_set<std::pair<track_node const*, track_node const*>> reserve_segs_;

   TrackGraph(Type type);
   ~TrackGraph();
   TrackGraph(const TrackGraph&) = delete;
   TrackGraph& operator=(const TrackGraph&) = delete;
};

/**
 * @brief
 *
 */
struct TrackGraph::iterator {
   friend class TrackGraph;
   friend class TrackPos;

public:
   iterator() : cur_{nullptr}, sw_state_{} {}
   iterator& operator++();
   iterator& operator--();
   bool operator==(const iterator& other) const { return cur_ == other.cur_; };
   bool operator!=(const iterator& other) const { return !(*this == other); };
   track_node const* operator*() const { return cur_; }

private:
   iterator(track_node const* node, SwitchState sw_state) : cur_{node}, sw_state_{sw_state} {}
   track_node const* cur_;
   SwitchState sw_state_;
};

/**
 * @brief
 * Describes 1 specific location on the track exactly, as an (+/-) from a node.
 * Note that the +offset must be <= the length of the edge outgoing from the
 * node, and the -offset must be <= the length of the edge incoming the node.
 */
struct TrackGraph::Pos {
public:
   Pos(track_node const* node, int64_t offset) : node_{node}, offset_{offset} {}
   TrackGraph::iterator it() const {
      TrackGraph& track = TrackGraph::inst();
      return TrackGraph::iterator{node_, track.sw_state_};
   }
   auto offset() const { return offset_; }

private:
   track_node const* node_;
   int64_t offset_;
};
