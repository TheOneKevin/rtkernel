#pragma once

#include <stdint.h>

#include "rpc_wrapper/marklin.h"

struct track_node;
struct track_edge;
struct TrackLocation;
using rpc_wrapper::marklin::_::SensorId;

/**
 * @brief
 * Holds entire track state, the connectivity information as well as all the
 * switch position settings. It encapsulates the opaque track graph structre
 * and supports querying nodes and constructing graph iterators.
 */
class TrackGraph {
public:
   struct iterator;

public:
   static TrackGraph& get();
   track_node const* get_sensor(SensorId);
   track_node const* get_switch(int id);

private:
   TrackGraph();
};

/**
 * @brief
 *
 */
struct TrackGraph::iterator {
   friend class TrackGraph;
   friend class TrackLocation;

public:
   iterator() : cur_{nullptr} {}

private:
   iterator(track_node const* st) : cur_{st} {}
   track_node const* cur_;
};

/**
 * @brief
 * Describes 1 specific location on the track exactly, as an (+/-) from a node.
 * Note that the +offset must be <= the length of the edge outgoing from the
 * node, and the -offset must be <= the length of the edge incoming the node.
 */
struct TrackLocation {
public:
   TrackGraph::iterator it() const;

private:
   track_node const* node_;
   int64_t offset_;
};
