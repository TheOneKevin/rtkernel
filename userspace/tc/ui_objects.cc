#include "ui_objects.h"

#include <jinxes/app.h>

#include "data/objects.a.inc"

const UiObjectStore::PointVec UiObjectStore::empty_point_vec{};
const UiObjectStore::StringVec UiObjectStore::empty_str_vec{};

UiObjectStore::UiObjectStore(bool track_a)
      : object_map_{},
        coord_map_{},
        segment_arr_{object_store::tracka::segment_sensor_map},
        ui_dims_{object_store::tracka::ui_dims},
        ui_data_{object_store::tracka::ui_data} {
   if (track_a) {
      object_store::tracka::init(object_map_);
      for (auto& [k, v] : object_map_) {
         for (auto& p : v) {
            uint8_t x = (uint8_t)(p.x & 0xFF);
            uint8_t y = (uint8_t)(p.y & 0xFF);
            uint8_t combined = ((uint16_t)x) | ((uint16_t)y << 8);
            coord_map_[combined].push_back(k);
         }
      }
   }
}

UiObjectStore& UiObjectStore::inst() {
   static UiObjectStore inst_a_{true};
   return inst_a_;
}

UiObjectStore::PointVec const& UiObjectStore::find_points(const char* name) const {
   auto it = object_map_.find(name);
   if (it != object_map_.end()) {
      return it->second;
   }
   return empty_point_vec;
}

UiObjectStore::StringVec const& UiObjectStore::find_objects(Point p) const {
   uint8_t x = (uint8_t)(p.x & 0xFF);
   uint8_t y = (uint8_t)(p.y & 0xFF);
   uint8_t combined = ((uint16_t)x) | ((uint16_t)y << 8);
   auto it = coord_map_.find(combined);
   if (it != coord_map_.end()) {
      return it->second;
   }
   return empty_str_vec;
}
