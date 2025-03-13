#pragma once

#include <core/constants.h>

#include "components.h"  // IWYU pragma: keep
#include "framebuffer.h" // IWYU pragma: keep

struct SensorId {
   char bank;
   int idx;
};

App& GetTC1App();
void HandleInput(char c);
void HandleTimeUpdate(tick_t time);
void HandleIdleUpdate(uint64_t idle, uint64_t total);

void initialize_ui_data();
SensorId get_sensor_at(Point p);
char get_switch_at(Point p);
const char* get_track_ui_data();
Point get_track_ui_dims();
const unsigned char* get_coords_for_switch(int switch_id);
const unsigned char* get_coords_for_sensor(char bank, int id);
