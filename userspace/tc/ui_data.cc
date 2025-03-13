#include "data/ui_data.inc"

#include "tc1.h"

static char sensor_label_map[tracka_ui_height * tracka_ui_width];
static char switch_label_map[tracka_ui_height * tracka_ui_width];

static void add_points_to(char unsigned const* point_array, char label, char* map, int width) {
   char unsigned const* ptr = point_array;
   while (*ptr != 255 && *(ptr + 1) != 255) {
      char x = *ptr;
      char y = *(ptr + 1);
      map[y * width + x] = label;
      ptr += 2;
   }
}

static SensorId sensor_from_label(int label) {
   int idx = label / 5;
   char bank = 'A' + (label % 5);
   return SensorId{bank, idx * 2 + 1};
}

void initialize_ui_data() {
   int label;
   const unsigned char* arr;
   label = 0;
   memset(sensor_label_map, 255, sizeof(sensor_label_map));
   memset(switch_label_map, 255, sizeof(switch_label_map));
   for (int i = 1; i <= 16; i += 2) {
      arr = get_coords_for_sensor('A', i);
      add_points_to(arr, label++, sensor_label_map, tracka_ui_width);
      arr = get_coords_for_sensor('B', i);
      add_points_to(arr, label++, sensor_label_map, tracka_ui_width);
      arr = get_coords_for_sensor('C', i);
      add_points_to(arr, label++, sensor_label_map, tracka_ui_width);
      arr = get_coords_for_sensor('D', i);
      add_points_to(arr, label++, sensor_label_map, tracka_ui_width);
      arr = get_coords_for_sensor('E', i);
      add_points_to(arr, label++, sensor_label_map, tracka_ui_width);
   }
   label = 1;
   for (int i = 1; i <= 18; i++) {
      arr = get_coords_for_switch(i);
      add_points_to(arr, label++, switch_label_map, tracka_ui_width);
   }
   for (label = 0x99; label <= 0x9C; label++) {
      arr = get_coords_for_switch(label);
      add_points_to(arr, label, switch_label_map, tracka_ui_width);
   }
}

SensorId get_sensor_at(Point p) {
   if (!p.in_bounds(Point{tracka_ui_width, tracka_ui_height})) {
      return SensorId{'\0', -1};
   }
   int label = sensor_label_map[p.x + p.y * tracka_ui_width];
   if (label == 255) {
      return SensorId{'\0', -1};
   }
   return sensor_from_label(label);
}

char get_switch_at(Point p) {
   if (!p.in_bounds(Point{tracka_ui_width, tracka_ui_height})) {
      return 255;
   }
   return switch_label_map[p.x + p.y * tracka_ui_width];
}

const char* get_track_ui_data() { return tracka_ui; }

Point get_track_ui_dims() { return Point{tracka_ui_width, tracka_ui_height}; }
