#include <map>

static const std::map<uint8_t, std::map<double, double>> alpha_table{
   { 55, {
      // missing for speed lv 5 { ,  },
      { 1.743, 62.540 },
      { 3.364, 41.532 },
      { 5.158, 39.090 }
   } },

   { 77, {
      { 0.903, 159.429 },
      { 2.296,  69.239 },
      { 4.055,  51.085 },
      { 6.189,  42.189 }
   } }
};
