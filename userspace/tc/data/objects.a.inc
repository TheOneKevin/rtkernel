// Auto-generated file. Do not edit manually.
#include <vector>
#include <string>
#include <unordered_map>
#include <utility>
#include <array>

namespace object_store::tracka {
using jinxes::Point;

// UI Layout definition
static const Point ui_dims( 97, 31 );
static const char* ui_data = 
    "╭─[Track A System Diagram]───────────────────────────────────────────────┬[Trains]──────────────╮\r\n"
    "│                                                                        │                      │\r\n"
    "│   ╟───────────────▧╌◀┯╌╌╌╌╌╌╌◀┯╌▧───────────────────────▧──────▧─╌◀╮   │                      │\r\n"
    "│                      │        │                                    ┃   │                      │\r\n"
    "│   ╟───────────▧╌◀┯╌╌▷╯  ╭◁╌╌╌▷╯                                    ┃   │                      │\r\n"
    "│                  │      │                                          ┃   │                      │\r\n"
    "│   ╟────▧───────╌▷╯      ┣▶╌──▧────╌┯▶╌▧───────────▧╌◀┯╌─▧──────▧╌╌▷┫   ├──────────────────────┤\r\n"
    "│                        ╱           │                 │             ╿   │                      │\r\n"
    "│                       ▧            ╰◁╌▧╌╮   ╤   ╭╌▧╌▷╯             │   │                      │\r\n"
    "│                       │                 │   ╳   │                  │   │                      │\r\n"
    "│                       │                 ╰▧╌◀╆▶╌▧╯                  │   │                      │\r\n"
    "│                       │                     ┋                      │   │                      │\r\n"
    "│                       ▧                 ╭▧╌◀╉▶╌▧╮                  │   ├──────────────────────┤\r\n"
    "│                        ╲                │   ╳   │                  ╽   │                      │\r\n"
    "│                         ╰┯▶╌───▧──╌┯▶╌▧╌╯   ╧   ╰╌▧╌◀┯╌─▧──────▧─╌▷┫   │                      │\r\n"
    "│                          │         │                 │             ┃   │                      │\r\n"
    "│   ╟──────▧───────╌▷╮     │         ╰◁╌▧───────────▧╌▷╯             ┃   │                      │\r\n"
    "│                    │     │                                         ┃   │                      │\r\n"
    "│   ╟─▧───────────▧╌◀┻╌▷╮  ╰◁╌───▧─╌┯▶╌─▧───────────▧─╌◀┯╌▧──────▧─╌◀╯   ├──────────────────────┤\r\n"
    "│                       │           │                   │                │                      │\r\n"
    "│   ╟─▧──────────────▧╌◀┻╌╌╌╌╌╌╌▷╮  ╰◁╌╌◀┯╌───────╌┯▶╌╌▷╯                │                      │\r\n"
    "│                                │       │         │                     │                      │\r\n"
    "│   ╟─▧───────────────────────▧╌◀┻╌──▧─╌▷╯         ╰◁╌─▧─────────────╢   │                      │\r\n"
    "│                                                                        │                      │\r\n"
    "╰──┬[                                                                ]┬──┴──────────────────────╯\r\n"
    "   ╰[                                                                ]╯                          \r\n"
    "                                                                                                 \r\n"
    "    ╭───────────────────────────────────────────────────────────────────────────────────────╮    \r\n"
    "    │ >                                                                                     │    \r\n"
    "    ╰───────────────────────────────────────────────────────────────────────────────────────╯    \r\n"
    "                                                                                                 \r\n";


// Array mapping segments to sensors that touch them
// Each segment has 10 bytes (2 bytes per bank A-E)
// First byte for bank A has bits for indices 1-8 (MSB to LSB)
// Second byte for bank A has bits for indices 9-16 (MSB to LSB), etc.
static constexpr std::array<std::array<unsigned char, 10>, 34> segment_sensor_map = { {
   {128,0,0,0,0,0,0,0,0,0},
   {0,8,0,0,0,0,0,0,0,0},
   {0,2,0,0,0,0,0,0,0,0},
   {128,10,0,0,0,8,0,0,0,0},
   {0,0,0,0,0,32,0,0,0,0},
   {0,0,8,0,0,32,0,0,0,2},
   {0,0,0,0,0,8,0,0,2,0},
   {0,0,8,0,0,0,32,0,0,0},
   {0,0,0,0,0,0,32,0,40,0},
   {0,0,0,0,0,0,2,0,2,0},
   {0,0,0,0,0,0,8,0,8,0},
   {0,0,0,0,0,0,10,128,0,128},
   {0,0,0,0,0,0,0,0,0,136},
   {0,0,0,0,0,0,0,128,0,32},
   {0,0,0,0,0,0,0,10,0,8},
   {0,0,0,0,0,0,0,32,0,32},
   {0,0,0,0,34,0,0,0,0,0},
   {0,0,0,0,0,2,0,32,0,0},
   {0,0,0,0,8,2,0,0,0,0},
   {0,0,128,0,0,0,0,8,0,0},
   {0,0,160,0,0,128,0,0,0,0},
   {0,0,32,0,128,0,0,0,0,0},
   {0,0,0,0,0,0,0,0,128,2},
   {0,0,0,8,128,0,128,0,128,0},
   {0,0,0,0,0,0,128,0,32,0},
   {0,0,0,8,0,0,0,2,0,0},
   {0,0,0,0,8,128,0,0,0,0},
   {32,0,0,2,0,0,0,0,0,0},
   {10,160,0,0,2,0,0,0,0,0},
   {0,32,0,0,0,0,0,0,0,0},
   {0,128,2,0,0,0,0,0,0,0},
   {2,0,0,32,0,0,0,0,0,0},
   {8,0,0,128,0,0,0,0,0,0},
   {0,0,0,0,32,0,0,0,0,0}
   
} };

static void init(std::unordered_map<std::string, std::vector<Point>>& object_map) {
   // Initialize the object map with predefined coordinates
   object_map["seg1"] = { Point{ 19, 2 },  Point{ 18, 2 },  Point{ 17, 2 },  Point{ 16, 2 },  Point{ 15, 2 },  Point{ 14, 2 },  Point{ 12, 2 },  Point{ 10, 2 },  Point{ 13, 2 },  Point{ 11, 2 },  Point{ 9, 2 },  Point{ 5, 2 },  Point{ 6, 2 },  Point{ 7, 2 },  Point{ 8, 2 }, };
   object_map["seg2"] = { Point{ 15, 4 },  Point{ 14, 4 },  Point{ 11, 4 },  Point{ 13, 4 },  Point{ 12, 4 },  Point{ 10, 4 },  Point{ 9, 4 },  Point{ 8, 4 },  Point{ 7, 4 },  Point{ 6, 4 },  Point{ 5, 4 }, };
   object_map["seg3"] = { Point{ 8, 6 },  Point{ 7, 6 },  Point{ 6, 6 },  Point{ 5, 6 }, };
   object_map["seg4"] = { Point{ 23, 2 },  Point{ 23, 3 },  Point{ 23, 4 },  Point{ 22, 4 },  Point{ 19, 4 },  Point{ 21, 4 },  Point{ 18, 4 },  Point{ 19, 5 },  Point{ 19, 6 },  Point{ 18, 6 },  Point{ 17, 4 },  Point{ 20, 4 },  Point{ 21, 2 },  Point{ 22, 2 },  Point{ 17, 6 },  Point{ 16, 6 },  Point{ 14, 6 },  Point{ 15, 6 },  Point{ 13, 6 },  Point{ 11, 6 },  Point{ 10, 6 },  Point{ 12, 6 },  Point{ 24, 2 },  Point{ 25, 2 },  Point{ 27, 2 },  Point{ 28, 2 },  Point{ 26, 2 },  Point{ 29, 2 },  Point{ 30, 2 },  Point{ 31, 2 },  Point{ 32, 2 },  Point{ 33, 2 },  Point{ 32, 3 },  Point{ 32, 4 },  Point{ 31, 4 },  Point{ 30, 4 }, };
   object_map["seg5"] = { Point{ 29, 4 },  Point{ 28, 4 },  Point{ 27, 4 },  Point{ 26, 4 },  Point{ 26, 5 },  Point{ 26, 6 },  Point{ 27, 6 },  Point{ 28, 6 },  Point{ 29, 6 },  Point{ 30, 6 },  Point{ 25, 7 }, };
   object_map["seg6"] = { Point{ 32, 6 },  Point{ 33, 6 },  Point{ 34, 6 },  Point{ 36, 6 },  Point{ 35, 6 },  Point{ 37, 6 },  Point{ 38, 6 },  Point{ 39, 6 },  Point{ 37, 7 },  Point{ 37, 8 },  Point{ 38, 8 },  Point{ 39, 8 }, };
   object_map["seg7"] = { Point{ 35, 2 },  Point{ 36, 2 },  Point{ 37, 2 },  Point{ 53, 2 },  Point{ 55, 2 },  Point{ 56, 2 },  Point{ 57, 2 },  Point{ 54, 2 },  Point{ 52, 2 },  Point{ 50, 2 },  Point{ 38, 2 },  Point{ 40, 2 },  Point{ 41, 2 },  Point{ 42, 2 },  Point{ 47, 2 },  Point{ 48, 2 },  Point{ 49, 2 },  Point{ 51, 2 },  Point{ 43, 2 },  Point{ 44, 2 },  Point{ 46, 2 },  Point{ 45, 2 },  Point{ 39, 2 }, };
   object_map["seg8"] = { Point{ 41, 6 },  Point{ 42, 6 },  Point{ 43, 6 },  Point{ 44, 6 },  Point{ 45, 6 },  Point{ 46, 6 },  Point{ 47, 6 },  Point{ 48, 6 },  Point{ 49, 6 },  Point{ 50, 6 },  Point{ 51, 6 }, };
   object_map["seg9"] = { Point{ 53, 6 },  Point{ 53, 8 },  Point{ 54, 8 },  Point{ 55, 8 },  Point{ 55, 7 },  Point{ 55, 6 },  Point{ 54, 6 },  Point{ 56, 6 },  Point{ 57, 6 }, };
   object_map["seg10"] = { Point{ 59, 2 },  Point{ 61, 2 },  Point{ 60, 2 },  Point{ 62, 2 },  Point{ 63, 2 },  Point{ 64, 2 }, };
   object_map["seg11"] = { Point{ 59, 6 },  Point{ 60, 6 },  Point{ 61, 6 },  Point{ 62, 6 },  Point{ 63, 6 },  Point{ 64, 6 }, };
   object_map["seg12"] = { Point{ 66, 2 },  Point{ 67, 2 },  Point{ 68, 2 },  Point{ 69, 2 },  Point{ 69, 3 },  Point{ 69, 4 },  Point{ 69, 5 },  Point{ 69, 6 },  Point{ 69, 7 },  Point{ 69, 8 },  Point{ 69, 9 },  Point{ 69, 10 },  Point{ 69, 11 },  Point{ 69, 12 },  Point{ 69, 13 },  Point{ 69, 14 },  Point{ 69, 17 },  Point{ 69, 18 },  Point{ 69, 15 },  Point{ 69, 16 },  Point{ 66, 6 },  Point{ 67, 6 },  Point{ 68, 6 },  Point{ 66, 14 },  Point{ 67, 14 },  Point{ 68, 14 },  Point{ 66, 18 },  Point{ 67, 18 },  Point{ 68, 18 }, };
   object_map["seg13"] = { Point{ 64, 14 },  Point{ 63, 14 },  Point{ 62, 14 },  Point{ 61, 14 },  Point{ 60, 14 },  Point{ 59, 14 }, };
   object_map["seg14"] = { Point{ 64, 18 },  Point{ 63, 18 },  Point{ 62, 18 },  Point{ 61, 18 },  Point{ 60, 18 },  Point{ 59, 18 }, };
   object_map["seg15"] = { Point{ 57, 14 },  Point{ 56, 14 },  Point{ 55, 14 },  Point{ 54, 14 },  Point{ 53, 14 },  Point{ 55, 15 },  Point{ 55, 16 },  Point{ 53, 16 },  Point{ 54, 16 }, };
   object_map["seg16"] = { Point{ 57, 18 },  Point{ 55, 18 },  Point{ 56, 18 },  Point{ 54, 18 },  Point{ 53, 18 },  Point{ 56, 19 },  Point{ 56, 20 },  Point{ 55, 20 },  Point{ 54, 20 }, };
   object_map["seg17"] = { Point{ 53, 20 },  Point{ 52, 20 },  Point{ 50, 20 },  Point{ 51, 20 },  Point{ 51, 21 },  Point{ 51, 22 },  Point{ 52, 22 },  Point{ 53, 22 },  Point{ 54, 22 },  Point{ 49, 20 },  Point{ 48, 20 },  Point{ 47, 20 },  Point{ 46, 20 },  Point{ 45, 20 },  Point{ 44, 20 },  Point{ 43, 20 },  Point{ 42, 20 },  Point{ 40, 20 },  Point{ 41, 20 },  Point{ 41, 21 },  Point{ 41, 22 },  Point{ 40, 22 },  Point{ 38, 22 },  Point{ 39, 22 },  Point{ 39, 20 }, };
   object_map["seg18"] = { Point{ 49, 18 },  Point{ 50, 18 },  Point{ 51, 18 },  Point{ 41, 18 },  Point{ 42, 18 },  Point{ 43, 18 },  Point{ 44, 18 },  Point{ 45, 18 },  Point{ 46, 18 },  Point{ 47, 18 },  Point{ 48, 18 }, };
   object_map["seg19"] = { Point{ 34, 18 },  Point{ 35, 18 },  Point{ 36, 18 },  Point{ 37, 18 },  Point{ 38, 18 },  Point{ 39, 18 },  Point{ 36, 19 },  Point{ 36, 20 },  Point{ 37, 20 },  Point{ 38, 20 }, };
   object_map["seg20"] = { Point{ 41, 16 },  Point{ 42, 16 },  Point{ 43, 16 },  Point{ 45, 16 },  Point{ 46, 16 },  Point{ 44, 16 },  Point{ 47, 16 },  Point{ 48, 16 },  Point{ 49, 16 },  Point{ 50, 16 },  Point{ 51, 16 }, };
   object_map["seg21"] = { Point{ 34, 14 },  Point{ 35, 14 },  Point{ 37, 14 },  Point{ 38, 14 },  Point{ 39, 14 },  Point{ 36, 14 },  Point{ 37, 15 },  Point{ 37, 16 },  Point{ 38, 16 },  Point{ 39, 16 }, };
   object_map["seg22"] = { Point{ 41, 14 },  Point{ 42, 14 },  Point{ 42, 13 },  Point{ 42, 12 }, };
   object_map["seg23"] = { Point{ 41, 8 },  Point{ 42, 8 },  Point{ 42, 9 },  Point{ 42, 10 }, };
   object_map["seg24"] = { Point{ 47, 10 },  Point{ 48, 10 },  Point{ 46, 9 },  Point{ 46, 10 },  Point{ 45, 10 },  Point{ 44, 10 },  Point{ 46, 12 },  Point{ 46, 11 },  Point{ 45, 12 },  Point{ 44, 12 },  Point{ 48, 12 },  Point{ 47, 12 },  Point{ 46, 13 }, };
   object_map["seg25"] = { Point{ 51, 8 },  Point{ 50, 8 },  Point{ 50, 9 },  Point{ 50, 10 }, };
   object_map["seg26"] = { Point{ 50, 12 },  Point{ 50, 13 },  Point{ 50, 14 },  Point{ 51, 14 }, };
   object_map["seg27"] = { Point{ 32, 14 },  Point{ 31, 14 },  Point{ 29, 14 },  Point{ 28, 14 },  Point{ 30, 14 },  Point{ 25, 13 },  Point{ 26, 14 },  Point{ 27, 14 },  Point{ 27, 15 },  Point{ 27, 16 },  Point{ 27, 17 },  Point{ 27, 18 },  Point{ 28, 18 },  Point{ 30, 18 },  Point{ 31, 18 },  Point{ 32, 18 },  Point{ 29, 18 }, };
   object_map["seg28"] = { Point{ 24, 9 },  Point{ 24, 10 },  Point{ 24, 11 }, };
   object_map["seg29"] = { Point{ 19, 18 },  Point{ 22, 18 },  Point{ 23, 18 },  Point{ 21, 18 },  Point{ 20, 18 },  Point{ 19, 16 },  Point{ 18, 16 },  Point{ 17, 16 },  Point{ 16, 16 },  Point{ 13, 16 },  Point{ 12, 16 },  Point{ 15, 16 },  Point{ 14, 16 },  Point{ 20, 16 },  Point{ 21, 16 },  Point{ 21, 17 },  Point{ 24, 18 },  Point{ 23, 20 },  Point{ 22, 20 },  Point{ 24, 19 },  Point{ 24, 20 },  Point{ 26, 20 },  Point{ 25, 20 },  Point{ 27, 20 },  Point{ 28, 20 },  Point{ 30, 20 },  Point{ 31, 20 },  Point{ 29, 20 },  Point{ 32, 20 },  Point{ 33, 20 },  Point{ 33, 21 },  Point{ 33, 22 },  Point{ 31, 22 },  Point{ 32, 22 },  Point{ 34, 22 },  Point{ 35, 22 },  Point{ 36, 22 }, };
   object_map["seg30"] = { Point{ 10, 16 },  Point{ 9, 16 },  Point{ 7, 16 },  Point{ 8, 16 },  Point{ 6, 16 },  Point{ 5, 16 }, };
   object_map["seg31"] = { Point{ 7, 18 },  Point{ 8, 18 },  Point{ 9, 18 },  Point{ 10, 18 },  Point{ 11, 18 },  Point{ 12, 18 },  Point{ 14, 18 },  Point{ 15, 18 },  Point{ 16, 18 },  Point{ 17, 18 },  Point{ 13, 18 }, };
   object_map["seg32"] = { Point{ 20, 20 },  Point{ 19, 20 },  Point{ 18, 20 },  Point{ 16, 20 },  Point{ 15, 20 },  Point{ 17, 20 },  Point{ 14, 20 },  Point{ 13, 20 },  Point{ 12, 20 },  Point{ 11, 20 },  Point{ 9, 20 },  Point{ 7, 20 },  Point{ 8, 20 },  Point{ 10, 20 }, };
   object_map["seg33"] = { Point{ 29, 22 },  Point{ 28, 22 },  Point{ 27, 22 },  Point{ 26, 22 },  Point{ 23, 22 },  Point{ 24, 22 },  Point{ 25, 22 },  Point{ 7, 22 },  Point{ 9, 22 },  Point{ 8, 22 },  Point{ 10, 22 },  Point{ 11, 22 },  Point{ 12, 22 },  Point{ 13, 22 },  Point{ 14, 22 },  Point{ 16, 22 },  Point{ 15, 22 },  Point{ 17, 22 },  Point{ 20, 22 },  Point{ 18, 22 },  Point{ 19, 22 },  Point{ 21, 22 },  Point{ 22, 22 }, };
   object_map["seg34"] = { Point{ 56, 22 },  Point{ 57, 22 },  Point{ 58, 22 },  Point{ 59, 22 },  Point{ 61, 22 },  Point{ 60, 22 },  Point{ 62, 22 },  Point{ 63, 22 },  Point{ 64, 22 },  Point{ 65, 22 },  Point{ 66, 22 },  Point{ 67, 22 },  Point{ 68, 22 }, };
   object_map["A15.16"] = { Point{ 9, 6 }, };
   object_map["A13.14"] = { Point{ 16, 4 }, };
   object_map["S12"] = { Point{ 22, 2 },  Point{ 23, 2 },  Point{ 23, 3 },  Point{ 23, 4 },  Point{ 22, 4 }, };
   object_map["A1.2"] = { Point{ 20, 2 }, };
   object_map["S4"] = { Point{ 18, 4 },  Point{ 19, 4 },  Point{ 19, 6 },  Point{ 19, 5 },  Point{ 18, 6 }, };
   object_map["S11"] = { Point{ 31, 2 },  Point{ 32, 2 },  Point{ 32, 3 },  Point{ 32, 4 },  Point{ 31, 4 }, };
   object_map["S14"] = { Point{ 27, 4 },  Point{ 26, 4 },  Point{ 26, 5 },  Point{ 27, 6 },  Point{ 26, 6 }, };
   object_map["C11.12"] = { Point{ 31, 6 }, };
   object_map["C13.14"] = { Point{ 34, 2 }, };
   object_map["S13"] = { Point{ 38, 6 },  Point{ 37, 6 },  Point{ 37, 7 },  Point{ 37, 8 },  Point{ 38, 8 }, };
   object_map["B5.6"] = { Point{ 40, 6 }, };
   object_map["E15.16"] = { Point{ 40, 8 }, };
   object_map["A3.4"] = { Point{ 24, 8 }, };
   object_map["B15.16"] = { Point{ 24, 12 }, };
   object_map["S15"] = { Point{ 27, 14 },  Point{ 28, 14 },  Point{ 27, 15 },  Point{ 27, 16 },  Point{ 27, 18 },  Point{ 27, 17 },  Point{ 28, 18 }, };
   object_map["C9.10"] = { Point{ 33, 14 }, };
   object_map["C5.6"] = { Point{ 33, 18 }, };
   object_map["S16"] = { Point{ 37, 14 },  Point{ 38, 14 },  Point{ 37, 15 },  Point{ 37, 16 },  Point{ 38, 16 }, };
   object_map["S6"] = { Point{ 37, 18 },  Point{ 36, 18 },  Point{ 36, 19 },  Point{ 36, 20 },  Point{ 37, 20 }, };
   object_map["S1"] = { Point{ 20, 16 },  Point{ 21, 16 },  Point{ 21, 17 },  Point{ 20, 18 },  Point{ 21, 18 }, };
   object_map["S2"] = { Point{ 23, 18 },  Point{ 24, 18 },  Point{ 24, 19 },  Point{ 24, 20 },  Point{ 23, 20 }, };
   object_map["S3"] = { Point{ 32, 20 },  Point{ 33, 20 },  Point{ 33, 21 },  Point{ 32, 22 },  Point{ 33, 22 }, };
   object_map["A11.12"] = { Point{ 11, 16 }, };
   object_map["B7.8"] = { Point{ 6, 18 }, };
   object_map["B11.12"] = { Point{ 6, 20 }, };
   object_map["B9.10"] = { Point{ 6, 22 }, };
   object_map["A9.10"] = { Point{ 18, 18 }, };
   object_map["A7.8"] = { Point{ 21, 20 }, };
   object_map["A5.6"] = { Point{ 30, 22 }, };
   object_map["C7.8"] = { Point{ 37, 22 }, };
   object_map["S18"] = { Point{ 40, 20 },  Point{ 41, 20 },  Point{ 41, 21 },  Point{ 41, 22 },  Point{ 40, 22 }, };
   object_map["C15.16"] = { Point{ 40, 18 }, };
   object_map["B1.2"] = { Point{ 40, 16 }, };
   object_map["B3.4"] = { Point{ 40, 14 }, };
   object_map["C1.2"] = { Point{ 43, 12 }, };
   object_map["E1.2"] = { Point{ 43, 10 }, };
   object_map["D1.2"] = { Point{ 49, 10 }, };
   object_map["B13.14"] = { Point{ 49, 12 }, };
   object_map["D3.4"] = { Point{ 52, 6 }, };
   object_map["E3.4"] = { Point{ 52, 8 }, };
   object_map["S10"] = { Point{ 54, 6 },  Point{ 55, 6 },  Point{ 55, 7 },  Point{ 55, 8 },  Point{ 54, 8 }, };
   object_map["E7.8"] = { Point{ 58, 2 }, };
   object_map["D7.8"] = { Point{ 65, 2 }, };
   object_map["E5.6"] = { Point{ 58, 6 }, };
   object_map["S9"] = { Point{ 68, 2 },  Point{ 69, 3 },  Point{ 69, 5 },  Point{ 69, 4 },  Point{ 69, 2 },  Point{ 69, 6 },  Point{ 68, 6 }, };
   object_map["S8"] = { Point{ 68, 14 },  Point{ 69, 14 },  Point{ 69, 15 },  Point{ 69, 16 },  Point{ 69, 18 },  Point{ 69, 17 },  Point{ 68, 18 }, };
   object_map["D5.6"] = { Point{ 65, 6 }, };
   object_map["E9.10"] = { Point{ 65, 14 }, };
   object_map["E13.14"] = { Point{ 58, 14 }, };
   object_map["D13.14"] = { Point{ 52, 16 }, };
   object_map["E11.12"] = { Point{ 58, 18 }, };
   object_map["D11.12"] = { Point{ 52, 18 }, };
   object_map["C3.4"] = { Point{ 55, 22 }, };
   object_map["S7"] = { Point{ 56, 18 },  Point{ 55, 18 },  Point{ 56, 19 },  Point{ 56, 20 },  Point{ 55, 20 }, };
   object_map["S5"] = { Point{ 52, 20 },  Point{ 51, 20 },  Point{ 51, 21 },  Point{ 51, 22 },  Point{ 52, 22 }, };
   object_map["S17"] = { Point{ 54, 14 },  Point{ 55, 14 },  Point{ 55, 15 },  Point{ 55, 16 },  Point{ 54, 16 }, };
   object_map["D15.16"] = { Point{ 52, 14 }, };
   object_map["X8"] = { Point{ 4, 16 }, };
   object_map["X7"] = { Point{ 4, 18 }, };
   object_map["X3"] = { Point{ 69, 22 }, };
   object_map["X1"] = { Point{ 46, 14 }, };
   object_map["X2"] = { Point{ 46, 8 }, };
   object_map["X6"] = { Point{ 4, 6 }, };
   object_map["X4"] = { Point{ 4, 4 }, };
   object_map["X5"] = { Point{ 4, 2 }, };
   object_map["X9"] = { Point{ 4, 22 }, };
   object_map["X10"] = { Point{ 4, 20 }, };
   object_map["D9.10"] = { Point{ 65, 18 }, };
   object_map["train1"] = { Point{ 74, 1 }, };
   object_map["train2"] = { Point{ 74, 7 }, };
   object_map["train3"] = { Point{ 74, 13 }, };
   object_map["train4"] = { Point{ 74, 19 }, };
   object_map["statusTL"] = { Point{ 5, 24 }, };
   object_map["statusBL"] = { Point{ 5, 25 }, };
   object_map["statusTR"] = { Point{ 68, 24 }, };
   object_map["statusBR"] = { Point{ 68, 25 }, };
   object_map["cmdL"] = { Point{ 8, 28 }, };
   object_map["cmdR"] = { Point{ 91, 28 }, };
   
}

} // namespace object_store::tracka