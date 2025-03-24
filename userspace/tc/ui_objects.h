#pragma once

#include <jinxes/components.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "jinxes/framebuffer.h"

class UiObjectStore {
   using Point = jinxes::Point;
   using PointVec = std::vector<Point>;
   using StringVec = std::vector<std::string>;
   using ObjectToCoordMap = std::unordered_map<std::string, PointVec>;
   using CoordToObjectMap = std::unordered_map<uint16_t, StringVec>;

public:
   static UiObjectStore& inst();
   PointVec const& find_points(const char* object_name) const;
   StringVec const& find_objects(Point at) const;
   auto const& segments() const { return segment_arr_; }
   Point ui_dims() const { return ui_dims_; }
   const char* ui_data() const { return ui_data_; }

private:
   UiObjectStore(bool track_a);

   static const PointVec empty_point_vec;
   static const StringVec empty_str_vec;
   ObjectToCoordMap object_map_;
   CoordToObjectMap coord_map_;
   std::array<std::array<unsigned char, 10>, 34> const& segment_arr_;
   const Point ui_dims_;
   const char* const ui_data_;
};
