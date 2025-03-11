#pragma once

#include <unordered_map>

struct LevelData {
   double velocity;
   double stop_dist;
   double acc;
};

using FromLvMap = std::unordered_map<uint8_t, LevelData>;
using LvMap = std::unordered_map<uint8_t, FromLvMap>;
using TrainMap = std::unordered_map<uint8_t, LvMap>;

// clang-format off
static TrainMap train_data = {
   { 54, {
      { 5, {
         {  0, { 203.93, 29.0,    33.92 } },
         {  8, { 204.62, 29.0,   -65.51 } },
         { 11, { 205.06, 30.0,  -128.0  } },
         { 14, { 204.96, 30.5,  -180.89 } },
      } },
      { 8, {
         {  0, { 347.16, 50.5,   48.13  } },
         {  5, { 349.05, 52.0,  145.18  } },
         { 11, { 349.33, 51.0,  -93.60  } },
         { 14, { 348.70, 52.0, -150.87  } },
      } },
      { 11, {
         {  0, { 474.04, 70.5,   52.38  } },
         {  5, { 478.28, 73.0,  163.52  } },
         {  8, { 475.86, 73.0,   98.25  } },
         { 14, { 475.78, 73.0,  -87.53  } },
      } },
      { 14, {
         {  0, { 557.78, 90.0,   53.30  } },
         {  5, { 560.75, 92.0,  150.41  } },
         {  8, { 562.64, 92.0,  158.66  } },
         { 11, { 565.17, 92.0,  149.28  } },
      } },
   } }
};
// clang-format on
