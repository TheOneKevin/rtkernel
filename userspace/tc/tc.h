#pragma once

#include <core/constants.h>

#include "jinxes/components.h"  // IWYU pragma: keep
#include "jinxes/framebuffer.h" // IWYU pragma: keep
#include "rpc_wrapper/interface.h"

using namespace jinxes;

struct SensorId {
   char bank;
   int idx;
};

App& GetTC1App();
void HandleInput(char c);
void HandleTimeUpdate(tick_t time);
void HandleIdleUpdate(uint64_t idle, uint64_t total);
void HandleTrackUpdate(rpc_wrapper::marklin::GlobalState st);
