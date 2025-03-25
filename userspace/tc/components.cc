#include "components.h"

#include <jinxes/components.h>

#include <memory>

#include "jinxes/framebuffer.h"
#include "rpc_wrapper/interface.h"
#include "ui_objects.h"

//===----------------------------------------------------------------------===//
// General Overlay class
//===----------------------------------------------------------------------===//

Overlay::Overlay(jinxes::App& app)
      : Component{app, UiObjectStore::inst().ui_dims().y, UiObjectStore::inst().ui_dims().x} {
   move_to(0, 0);
}

void Overlay::clear_fb() {
   auto [w, h] = dims();
   // Change all the pixels to be a modifier
   for (int i = 0; i < h; i++) {
      for (int j = 0; j < w; j++) {
         fb().at(i, j).attrs._ = 0;
         fb().at(i, j).attrs.is_modifier = 1;
      }
   }
}

//===----------------------------------------------------------------------===//
// Track labels
//===----------------------------------------------------------------------===//

TrackLabelOverlay::TrackLabelOverlay(jinxes::App& app) : Overlay{app} {
   char name[16];
   for (char bank = 0; bank < 5; bank++) {
      for (int i = 1; i <= 16; i += 2) {
         int width = sprintf(name, "%c%d.%d", 'A' + bank, i, i + 1);
         sensor_labels.emplace_back(add_label(name, width, 44));
      }
   }
   for (int i = 1; i <= 18; i++) {
      int width = sprintf(name, "S%d", i);
      switch_labels.emplace_back(add_label(name, width, 45));
   }
   for (int i = 1; i <= 10; i++) {
      int width = sprintf(name, "X%d", i);
      end_labels.emplace_back(add_label(name, width, 42));
   }
}

std::unique_ptr<jinxes::Label> TrackLabelOverlay::add_label(const char* buf, int width,
                                                            unsigned bg) {
   auto pt = UiObjectStore::inst().find_points(buf)[0];
   pt.y -= 1;
   auto l = std::make_unique<jinxes::Label>(app(), 1, width);
   l->move_to(pt);
   l->setattrs(jinxes::PixelAttrs{.is_modifier = 0, .has_bg = 1, .bg = bg, .bg_256 = 0});
   l->printf("%s", buf);
   return l;
}

void TrackLabelOverlay::render() {
   clear_fb();
   if (show_sensors_) {
      for (auto& l : sensor_labels) {
         fb().composite(l->fb(), l->position());
      }
   } else if (show_switches_) {
      for (auto& l : switch_labels) {
         fb().composite(l->fb(), l->position());
      }
   } else if (show_exits_) {
      for (auto& l : end_labels) {
         fb().composite(l->fb(), l->position());
      }
   }
}

//===----------------------------------------------------------------------===//
// Switches overlay
//===----------------------------------------------------------------------===//

SwitchOverlay::SwitchOverlay(jinxes::App& app, jinxes::Component& track)
      : Overlay{app}, track{track} {
   char name[16];
   for (int i = 1; i <= 18; i++) {
      int width = sprintf(name, "S%d", i);
      switch_labels.emplace_back(add_label(name, width));
   }
}

std::unique_ptr<jinxes::Label> SwitchOverlay::add_label(const char* buf, int width) {
   auto& pts = UiObjectStore::inst().find_points(buf);
   // 1. Find the bounding box of the points
   jinxes::Point min{255, 255}, max{0, 0};
   for (auto& p : pts) {
      max.x = std::max(p.x, max.x);
      max.y = std::max(p.y, max.y);
      min.x = std::min(p.x, min.x);
      min.y = std::min(p.y, min.y);
   }
   // 2. Calculate width and height and create the label
   int w = max.x - min.x + 1, h = max.y - min.y + 1;
   auto l = std::make_unique<jinxes::Label>(app(), h, w);
   l->move_to(min);
   l->setattrs(jinxes::PixelAttrs{.has_fg = 1, .fg = 35});
   // 3. For each point, print the curved variant
   for (auto& p : pts) {
      auto q = p - min;
      l->setcursor(q);
      auto cp = track.fb().at(p).codepoint;
      switch (cp) {
         case jinxes::pack_single_utf8_char("┃"):
            l->putc(jinxes::pack_single_utf8_char("│"));
            break;
         case jinxes::pack_single_utf8_char("│"):
            l->putc(jinxes::pack_single_utf8_char("┃"));
            break;
         case jinxes::pack_single_utf8_char("┯"):
            l->putc(jinxes::pack_single_utf8_char("┰"));
            break;
         case jinxes::pack_single_utf8_char("┷"):
            l->putc(jinxes::pack_single_utf8_char("┸"));
            break;
         case jinxes::pack_single_utf8_char("▷"):
            l->putc(jinxes::pack_single_utf8_char("◀"));
            break;
         case jinxes::pack_single_utf8_char("◁"):
            l->putc(jinxes::pack_single_utf8_char("▶"));
            break;
         case jinxes::pack_single_utf8_char("◀"):
            l->putc(jinxes::pack_single_utf8_char("▷"));
            break;
         case jinxes::pack_single_utf8_char("▶"):
            l->putc(jinxes::pack_single_utf8_char("◁"));
            break;
         default:
            l->putc(cp);
            break;
      }
   }
   return l;
}

void SwitchOverlay::render() {
   clear_fb();
   for (auto& l : switch_labels) {
      if(l->is_enabled()) fb().composite(l->fb(), l->position());
   }
}

void SwitchOverlay::on_switch_change(rpc_wrapper::marklin::SwitchState st) {
   using SwitchType = rpc_wrapper::marklin::SwitchState::Type;
   for(int i = 1; i <= 18; i++) {
      if(st.get_switch_type(i) == SwitchType::CURVED) {
         switch_labels[i-1]->enable();
      } else {
         switch_labels[i-1]->disable();
      }
   }
}

//===----------------------------------------------------------------------===//
// Sensor overlay
//===----------------------------------------------------------------------===//

SensorOverlay::SensorOverlay(jinxes::App& app) : Overlay{app} { reset(); }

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
