#include "components.h"

#include <jinxes/components.h>

#include "ui_objects.h"

/*

Sub Straight: ┯ ┷ ▷ ◁
Sub Curved:   ┰ ┸ ◀ ▶
Toggle: │ and ┃

*/

//===----------------------------------------------------------------------===//
// Sensor overlay
//===----------------------------------------------------------------------===//

SensorOverlay::SensorOverlay(jinxes::App& app)
      : Component{app, UiObjectStore::inst().ui_dims().y, UiObjectStore::inst().ui_dims().x} {
   reset();
}

void SensorOverlay::reset() {
   auto [w, h] = dims();
   // Change all the pixels to be a modifier
   for (int i = 0; i < h; i++) {
      for (int j = 0; j < w; j++) {
         fb().at(i, j).attrs._ = 0;
         fb().at(i, j).attrs.is_modifier = 1;
      }
   }
}

void SensorOverlay::highlight_sensor(char bank, int sensor, int fg, int bg) {
   // auto coords = get_coords_for_sensor(bank, sensor);
   // highlight(coords, fg, bg);
}

void SensorOverlay::highlight_switch(int id, int fg, int bg) {
   // auto coords = get_coords_for_switch(id);
   // highlight(coords, fg, bg);
}

/// @brief Highlight the coords (special data structure) with `fg` and
/// `bg`. Specify a negative color to have it be unset.
void SensorOverlay::highlight(const unsigned char* coords, int fg, int bg) {
   if (coords == nullptr) return;
   jinxes::Pixel p{};
   p.attrs.is_modifier = 1;
   if (fg >= 0) {
      p.attrs.has_fg = 1;
      p.attrs.fg = fg;
   }
   if (bg >= 0) {
      p.attrs.has_bg = 1;
      p.attrs.bg = bg;
   }
   auto ptr = coords;
   while (*ptr != 255) {
      char x = *ptr;
      char y = *(ptr + 1);
      fb().at(y, x) = p;
      ptr += 2;
   }
}
