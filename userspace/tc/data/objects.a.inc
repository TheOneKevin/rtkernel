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
   object_map["seg1"] = { Point{ 2, 19 },  Point{ 2, 18 },  Point{ 2, 17 },  Point{ 2, 16 },  Point{ 2, 15 },  Point{ 2, 14 },  Point{ 2, 12 },  Point{ 2, 10 },  Point{ 2, 13 },  Point{ 2, 11 },  Point{ 2, 9 },  Point{ 2, 5 },  Point{ 2, 6 },  Point{ 2, 7 },  Point{ 2, 8 }, };
   object_map["seg2"] = { Point{ 4, 15 },  Point{ 4, 14 },  Point{ 4, 11 },  Point{ 4, 13 },  Point{ 4, 12 },  Point{ 4, 10 },  Point{ 4, 9 },  Point{ 4, 8 },  Point{ 4, 7 },  Point{ 4, 6 },  Point{ 4, 5 }, };
   object_map["seg3"] = { Point{ 6, 8 },  Point{ 6, 7 },  Point{ 6, 6 },  Point{ 6, 5 }, };
   object_map["seg4"] = { Point{ 2, 23 },  Point{ 3, 23 },  Point{ 4, 23 },  Point{ 4, 22 },  Point{ 4, 19 },  Point{ 4, 21 },  Point{ 4, 18 },  Point{ 5, 19 },  Point{ 6, 19 },  Point{ 6, 18 },  Point{ 4, 17 },  Point{ 4, 20 },  Point{ 2, 21 },  Point{ 2, 22 },  Point{ 6, 17 },  Point{ 6, 16 },  Point{ 6, 14 },  Point{ 6, 15 },  Point{ 6, 13 },  Point{ 6, 11 },  Point{ 6, 10 },  Point{ 6, 12 },  Point{ 2, 24 },  Point{ 2, 25 },  Point{ 2, 27 },  Point{ 2, 28 },  Point{ 2, 26 },  Point{ 2, 29 },  Point{ 2, 30 },  Point{ 2, 31 },  Point{ 2, 32 },  Point{ 2, 33 },  Point{ 3, 32 },  Point{ 4, 32 },  Point{ 4, 31 },  Point{ 4, 30 }, };
   object_map["seg5"] = { Point{ 4, 29 },  Point{ 4, 28 },  Point{ 4, 27 },  Point{ 4, 26 },  Point{ 5, 26 },  Point{ 6, 26 },  Point{ 6, 27 },  Point{ 6, 28 },  Point{ 6, 29 },  Point{ 6, 30 },  Point{ 7, 25 }, };
   object_map["seg6"] = { Point{ 6, 32 },  Point{ 6, 33 },  Point{ 6, 34 },  Point{ 6, 36 },  Point{ 6, 35 },  Point{ 6, 37 },  Point{ 6, 38 },  Point{ 6, 39 },  Point{ 7, 37 },  Point{ 8, 37 },  Point{ 8, 38 },  Point{ 8, 39 }, };
   object_map["seg7"] = { Point{ 2, 35 },  Point{ 2, 36 },  Point{ 2, 37 },  Point{ 2, 53 },  Point{ 2, 55 },  Point{ 2, 56 },  Point{ 2, 57 },  Point{ 2, 54 },  Point{ 2, 52 },  Point{ 2, 50 },  Point{ 2, 38 },  Point{ 2, 40 },  Point{ 2, 41 },  Point{ 2, 42 },  Point{ 2, 47 },  Point{ 2, 48 },  Point{ 2, 49 },  Point{ 2, 51 },  Point{ 2, 43 },  Point{ 2, 44 },  Point{ 2, 46 },  Point{ 2, 45 },  Point{ 2, 39 }, };
   object_map["seg8"] = { Point{ 6, 41 },  Point{ 6, 42 },  Point{ 6, 43 },  Point{ 6, 44 },  Point{ 6, 45 },  Point{ 6, 46 },  Point{ 6, 47 },  Point{ 6, 48 },  Point{ 6, 49 },  Point{ 6, 50 },  Point{ 6, 51 }, };
   object_map["seg9"] = { Point{ 6, 53 },  Point{ 8, 53 },  Point{ 8, 54 },  Point{ 8, 55 },  Point{ 7, 55 },  Point{ 6, 55 },  Point{ 6, 54 },  Point{ 6, 56 },  Point{ 6, 57 }, };
   object_map["seg10"] = { Point{ 2, 59 },  Point{ 2, 61 },  Point{ 2, 60 },  Point{ 2, 62 },  Point{ 2, 63 },  Point{ 2, 64 }, };
   object_map["seg11"] = { Point{ 6, 59 },  Point{ 6, 60 },  Point{ 6, 61 },  Point{ 6, 62 },  Point{ 6, 63 },  Point{ 6, 64 }, };
   object_map["seg12"] = { Point{ 2, 66 },  Point{ 2, 67 },  Point{ 2, 68 },  Point{ 2, 69 },  Point{ 3, 69 },  Point{ 4, 69 },  Point{ 5, 69 },  Point{ 6, 69 },  Point{ 7, 69 },  Point{ 8, 69 },  Point{ 9, 69 },  Point{ 10, 69 },  Point{ 11, 69 },  Point{ 12, 69 },  Point{ 13, 69 },  Point{ 14, 69 },  Point{ 17, 69 },  Point{ 18, 69 },  Point{ 15, 69 },  Point{ 16, 69 },  Point{ 6, 66 },  Point{ 6, 67 },  Point{ 6, 68 },  Point{ 14, 66 },  Point{ 14, 67 },  Point{ 14, 68 },  Point{ 18, 66 },  Point{ 18, 67 },  Point{ 18, 68 }, };
   object_map["seg13"] = { Point{ 14, 64 },  Point{ 14, 63 },  Point{ 14, 62 },  Point{ 14, 61 },  Point{ 14, 60 },  Point{ 14, 59 }, };
   object_map["seg14"] = { Point{ 18, 64 },  Point{ 18, 63 },  Point{ 18, 62 },  Point{ 18, 61 },  Point{ 18, 60 },  Point{ 18, 59 }, };
   object_map["seg15"] = { Point{ 14, 57 },  Point{ 14, 56 },  Point{ 14, 55 },  Point{ 14, 54 },  Point{ 14, 53 },  Point{ 15, 55 },  Point{ 16, 55 },  Point{ 16, 53 },  Point{ 16, 54 }, };
   object_map["seg16"] = { Point{ 18, 57 },  Point{ 18, 55 },  Point{ 18, 56 },  Point{ 18, 54 },  Point{ 18, 53 },  Point{ 19, 56 },  Point{ 20, 56 },  Point{ 20, 55 },  Point{ 20, 54 }, };
   object_map["seg17"] = { Point{ 20, 53 },  Point{ 20, 52 },  Point{ 20, 50 },  Point{ 20, 51 },  Point{ 21, 51 },  Point{ 22, 51 },  Point{ 22, 52 },  Point{ 22, 53 },  Point{ 22, 54 },  Point{ 20, 49 },  Point{ 20, 48 },  Point{ 20, 47 },  Point{ 20, 46 },  Point{ 20, 45 },  Point{ 20, 44 },  Point{ 20, 43 },  Point{ 20, 42 },  Point{ 20, 40 },  Point{ 20, 41 },  Point{ 21, 41 },  Point{ 22, 41 },  Point{ 22, 40 },  Point{ 22, 38 },  Point{ 22, 39 },  Point{ 20, 39 }, };
   object_map["seg18"] = { Point{ 18, 49 },  Point{ 18, 50 },  Point{ 18, 51 },  Point{ 18, 41 },  Point{ 18, 42 },  Point{ 18, 43 },  Point{ 18, 44 },  Point{ 18, 45 },  Point{ 18, 46 },  Point{ 18, 47 },  Point{ 18, 48 }, };
   object_map["seg19"] = { Point{ 18, 34 },  Point{ 18, 35 },  Point{ 18, 36 },  Point{ 18, 37 },  Point{ 18, 38 },  Point{ 18, 39 },  Point{ 19, 36 },  Point{ 20, 36 },  Point{ 20, 37 },  Point{ 20, 38 }, };
   object_map["seg20"] = { Point{ 16, 41 },  Point{ 16, 42 },  Point{ 16, 43 },  Point{ 16, 45 },  Point{ 16, 46 },  Point{ 16, 44 },  Point{ 16, 47 },  Point{ 16, 48 },  Point{ 16, 49 },  Point{ 16, 50 },  Point{ 16, 51 }, };
   object_map["seg21"] = { Point{ 14, 34 },  Point{ 14, 35 },  Point{ 14, 37 },  Point{ 14, 38 },  Point{ 14, 39 },  Point{ 14, 36 },  Point{ 15, 37 },  Point{ 16, 37 },  Point{ 16, 38 },  Point{ 16, 39 }, };
   object_map["seg22"] = { Point{ 14, 41 },  Point{ 14, 42 },  Point{ 13, 42 },  Point{ 12, 42 }, };
   object_map["seg23"] = { Point{ 8, 41 },  Point{ 8, 42 },  Point{ 9, 42 },  Point{ 10, 42 }, };
   object_map["seg24"] = { Point{ 10, 47 },  Point{ 10, 48 },  Point{ 9, 46 },  Point{ 10, 46 },  Point{ 10, 45 },  Point{ 10, 44 },  Point{ 12, 46 },  Point{ 11, 46 },  Point{ 12, 45 },  Point{ 12, 44 },  Point{ 12, 48 },  Point{ 12, 47 },  Point{ 13, 46 }, };
   object_map["seg25"] = { Point{ 8, 51 },  Point{ 8, 50 },  Point{ 9, 50 },  Point{ 10, 50 }, };
   object_map["seg26"] = { Point{ 12, 50 },  Point{ 13, 50 },  Point{ 14, 50 },  Point{ 14, 51 }, };
   object_map["seg27"] = { Point{ 14, 32 },  Point{ 14, 31 },  Point{ 14, 29 },  Point{ 14, 28 },  Point{ 14, 30 },  Point{ 13, 25 },  Point{ 14, 26 },  Point{ 14, 27 },  Point{ 15, 27 },  Point{ 16, 27 },  Point{ 17, 27 },  Point{ 18, 27 },  Point{ 18, 28 },  Point{ 18, 30 },  Point{ 18, 31 },  Point{ 18, 32 },  Point{ 18, 29 }, };
   object_map["seg28"] = { Point{ 9, 24 },  Point{ 10, 24 },  Point{ 11, 24 }, };
   object_map["seg29"] = { Point{ 18, 19 },  Point{ 18, 22 },  Point{ 18, 23 },  Point{ 18, 21 },  Point{ 18, 20 },  Point{ 16, 19 },  Point{ 16, 18 },  Point{ 16, 17 },  Point{ 16, 16 },  Point{ 16, 13 },  Point{ 16, 12 },  Point{ 16, 15 },  Point{ 16, 14 },  Point{ 16, 20 },  Point{ 16, 21 },  Point{ 17, 21 },  Point{ 18, 24 },  Point{ 20, 23 },  Point{ 20, 22 },  Point{ 19, 24 },  Point{ 20, 24 },  Point{ 20, 26 },  Point{ 20, 25 },  Point{ 20, 27 },  Point{ 20, 28 },  Point{ 20, 30 },  Point{ 20, 31 },  Point{ 20, 29 },  Point{ 20, 32 },  Point{ 20, 33 },  Point{ 21, 33 },  Point{ 22, 33 },  Point{ 22, 31 },  Point{ 22, 32 },  Point{ 22, 34 },  Point{ 22, 35 },  Point{ 22, 36 }, };
   object_map["seg30"] = { Point{ 16, 10 },  Point{ 16, 9 },  Point{ 16, 7 },  Point{ 16, 8 },  Point{ 16, 6 },  Point{ 16, 5 }, };
   object_map["seg31"] = { Point{ 18, 7 },  Point{ 18, 8 },  Point{ 18, 9 },  Point{ 18, 10 },  Point{ 18, 11 },  Point{ 18, 12 },  Point{ 18, 14 },  Point{ 18, 15 },  Point{ 18, 16 },  Point{ 18, 17 },  Point{ 18, 13 }, };
   object_map["seg32"] = { Point{ 20, 20 },  Point{ 20, 19 },  Point{ 20, 18 },  Point{ 20, 16 },  Point{ 20, 15 },  Point{ 20, 17 },  Point{ 20, 14 },  Point{ 20, 13 },  Point{ 20, 12 },  Point{ 20, 11 },  Point{ 20, 9 },  Point{ 20, 7 },  Point{ 20, 8 },  Point{ 20, 10 }, };
   object_map["seg33"] = { Point{ 22, 29 },  Point{ 22, 28 },  Point{ 22, 27 },  Point{ 22, 26 },  Point{ 22, 23 },  Point{ 22, 24 },  Point{ 22, 25 },  Point{ 22, 7 },  Point{ 22, 9 },  Point{ 22, 8 },  Point{ 22, 10 },  Point{ 22, 11 },  Point{ 22, 12 },  Point{ 22, 13 },  Point{ 22, 14 },  Point{ 22, 16 },  Point{ 22, 15 },  Point{ 22, 17 },  Point{ 22, 20 },  Point{ 22, 18 },  Point{ 22, 19 },  Point{ 22, 21 },  Point{ 22, 22 }, };
   object_map["seg34"] = { Point{ 22, 56 },  Point{ 22, 57 },  Point{ 22, 58 },  Point{ 22, 59 },  Point{ 22, 61 },  Point{ 22, 60 },  Point{ 22, 62 },  Point{ 22, 63 },  Point{ 22, 64 },  Point{ 22, 65 },  Point{ 22, 66 },  Point{ 22, 67 },  Point{ 22, 68 }, };
   object_map["A15.16"] = { Point{ 6, 9 }, };
   object_map["A13.14"] = { Point{ 4, 16 }, };
   object_map["S12"] = { Point{ 2, 22 },  Point{ 2, 23 },  Point{ 3, 23 },  Point{ 4, 23 },  Point{ 4, 22 }, };
   object_map["A1.2"] = { Point{ 2, 20 }, };
   object_map["S4"] = { Point{ 4, 18 },  Point{ 4, 19 },  Point{ 6, 19 },  Point{ 5, 19 },  Point{ 6, 18 }, };
   object_map["S11"] = { Point{ 2, 31 },  Point{ 2, 32 },  Point{ 3, 32 },  Point{ 4, 32 },  Point{ 4, 31 }, };
   object_map["S14"] = { Point{ 4, 27 },  Point{ 4, 26 },  Point{ 5, 26 },  Point{ 6, 27 },  Point{ 6, 26 }, };
   object_map["C11.12"] = { Point{ 6, 31 }, };
   object_map["C13.14"] = { Point{ 2, 34 }, };
   object_map["S13"] = { Point{ 6, 38 },  Point{ 6, 37 },  Point{ 7, 37 },  Point{ 8, 37 },  Point{ 8, 38 }, };
   object_map["B5.6"] = { Point{ 6, 40 }, };
   object_map["E15.16"] = { Point{ 8, 40 }, };
   object_map["A3.4"] = { Point{ 8, 24 }, };
   object_map["B15.16"] = { Point{ 12, 24 }, };
   object_map["S15"] = { Point{ 14, 27 },  Point{ 14, 28 },  Point{ 15, 27 },  Point{ 16, 27 },  Point{ 18, 27 },  Point{ 17, 27 },  Point{ 18, 28 }, };
   object_map["C9.10"] = { Point{ 14, 33 }, };
   object_map["C5.6"] = { Point{ 18, 33 }, };
   object_map["S16"] = { Point{ 14, 37 },  Point{ 14, 38 },  Point{ 15, 37 },  Point{ 16, 37 },  Point{ 16, 38 }, };
   object_map["S6"] = { Point{ 18, 37 },  Point{ 18, 36 },  Point{ 19, 36 },  Point{ 20, 36 },  Point{ 20, 37 }, };
   object_map["S1"] = { Point{ 16, 20 },  Point{ 16, 21 },  Point{ 17, 21 },  Point{ 18, 20 },  Point{ 18, 21 }, };
   object_map["S2"] = { Point{ 18, 23 },  Point{ 18, 24 },  Point{ 19, 24 },  Point{ 20, 24 },  Point{ 20, 23 }, };
   object_map["S3"] = { Point{ 20, 32 },  Point{ 20, 33 },  Point{ 21, 33 },  Point{ 22, 32 },  Point{ 22, 33 }, };
   object_map["A11.12"] = { Point{ 16, 11 }, };
   object_map["B7.8"] = { Point{ 18, 6 }, };
   object_map["B11.12"] = { Point{ 20, 6 }, };
   object_map["B9.10"] = { Point{ 22, 6 }, };
   object_map["A9.10"] = { Point{ 18, 18 }, };
   object_map["A7.8"] = { Point{ 20, 21 }, };
   object_map["A5.6"] = { Point{ 22, 30 }, };
   object_map["C7.8"] = { Point{ 22, 37 }, };
   object_map["S18"] = { Point{ 20, 40 },  Point{ 20, 41 },  Point{ 21, 41 },  Point{ 22, 41 },  Point{ 22, 40 }, };
   object_map["C15.16"] = { Point{ 18, 40 }, };
   object_map["B1.2"] = { Point{ 16, 40 }, };
   object_map["B3.4"] = { Point{ 14, 40 }, };
   object_map["C1.2"] = { Point{ 12, 43 }, };
   object_map["E1.2"] = { Point{ 10, 43 }, };
   object_map["D1.2"] = { Point{ 10, 49 }, };
   object_map["B13.14"] = { Point{ 12, 49 }, };
   object_map["D3.4"] = { Point{ 6, 52 }, };
   object_map["E3.4"] = { Point{ 8, 52 }, };
   object_map["S10"] = { Point{ 6, 54 },  Point{ 6, 55 },  Point{ 7, 55 },  Point{ 8, 55 },  Point{ 8, 54 }, };
   object_map["E7.8"] = { Point{ 2, 58 }, };
   object_map["D7.8"] = { Point{ 2, 65 }, };
   object_map["E5.6"] = { Point{ 6, 58 }, };
   object_map["S9"] = { Point{ 2, 68 },  Point{ 3, 69 },  Point{ 5, 69 },  Point{ 4, 69 },  Point{ 2, 69 },  Point{ 6, 69 },  Point{ 6, 68 }, };
   object_map["S8"] = { Point{ 14, 68 },  Point{ 14, 69 },  Point{ 15, 69 },  Point{ 16, 69 },  Point{ 18, 69 },  Point{ 17, 69 },  Point{ 18, 68 }, };
   object_map["D5.6"] = { Point{ 6, 65 }, };
   object_map["E9.10"] = { Point{ 14, 65 }, };
   object_map["E13.14"] = { Point{ 14, 58 }, };
   object_map["D13.14"] = { Point{ 16, 52 }, };
   object_map["E11.12"] = { Point{ 18, 58 }, };
   object_map["D11.12"] = { Point{ 18, 52 }, };
   object_map["C3.4"] = { Point{ 22, 55 }, };
   object_map["S7"] = { Point{ 18, 56 },  Point{ 18, 55 },  Point{ 19, 56 },  Point{ 20, 56 },  Point{ 20, 55 }, };
   object_map["S5"] = { Point{ 20, 52 },  Point{ 20, 51 },  Point{ 21, 51 },  Point{ 22, 51 },  Point{ 22, 52 }, };
   object_map["S17"] = { Point{ 14, 54 },  Point{ 14, 55 },  Point{ 15, 55 },  Point{ 16, 55 },  Point{ 16, 54 }, };
   object_map["D15.16"] = { Point{ 14, 52 }, };
   object_map["X8"] = { Point{ 16, 4 }, };
   object_map["X7"] = { Point{ 18, 4 }, };
   object_map["X3"] = { Point{ 22, 69 }, };
   object_map["X1"] = { Point{ 14, 46 }, };
   object_map["X2"] = { Point{ 8, 46 }, };
   object_map["X6"] = { Point{ 6, 4 }, };
   object_map["X4"] = { Point{ 4, 4 }, };
   object_map["X5"] = { Point{ 2, 4 }, };
   object_map["X9"] = { Point{ 22, 4 }, };
   object_map["X10"] = { Point{ 20, 4 }, };
   object_map["D9.10"] = { Point{ 18, 65 }, };
   object_map["train1"] = { Point{ 1, 74 }, };
   object_map["train2"] = { Point{ 7, 74 }, };
   object_map["train3"] = { Point{ 13, 74 }, };
   object_map["train4"] = { Point{ 19, 74 }, };
   object_map["statusTL"] = { Point{ 24, 5 }, };
   object_map["statusBL"] = { Point{ 25, 5 }, };
   object_map["statusTR"] = { Point{ 24, 68 }, };
   object_map["statusBR"] = { Point{ 25, 68 }, };
   object_map["cmdL"] = { Point{ 28, 8 }, };
   object_map["cmdR"] = { Point{ 28, 91 }, };
   
}

} // namespace object_store::tracka