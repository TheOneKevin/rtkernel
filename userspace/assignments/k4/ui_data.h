#pragma once

#include "builder.h"

static const char initial_screen_buffer[] =
      // 1. Clear the screen
      "\033[2J"
      // 2. Move the cursor to the top of the screen
      "\033[1;1H"
      // 3. Print the main UI buffer
      "+-[Switches]------------------------------------+-[Realtime Sensors]-----------+\r\n"
      "|                                               |                              |\r\n"
      "|  ==={12: }={11: }====================.        | BANK A SENSORS               |\r\n"
      "|       /     /                         \\       |                              |\r\n"
      "|  =={4: } {14: }===={13: }={10: }=====. \\      |                              |\r\n"
      "|     /     /            \\   /          \\ \\     | BANK B SENSORS               |\r\n"
      "|  ==*     |              \\ /          {9: }    |                              |\r\n"
      "|          |         {9C: }|{9B: }       |      |                              |\r\n"
      "|          |         {99: }|{9A: }       |      | BANK C SENSORS               |\r\n"
      "|          |              / \\            |      |                              |\r\n"
      "|           \\            /   \\           |      |                              |\r\n"
      "|          {15: }===={16: }={17: }====={8: }    | BANK D SENSORS               |\r\n"
      "|             \\                         /       |                              |\r\n"
      "|              *===={6: }======={7: }==*        |                              |\r\n"
      "|  ======={1: }       |           |             | BANK E SENSORS               |\r\n"
      "|            \\        |           |             |                              |\r\n"
      "|  ========={2: }     |           |             |                              |\r\n"
      "|              \\       \\         /              |                              |\r\n"
      "|  ==========={3: }=={18: }==={5: }===========  |                              |\r\n"
      "|                                               |                              |\r\n"
      "+-[Time]-----------------------------------------------------------------------+\r\n"
      "| Idle time:                                                                   |\r\n"
      "| Uptime (mm:ss:ds):                                                           |\r\n"
      "+-[Command Prompt]-------------------------------------------------------------+\r\n"
      "| Type your command below:                                                     |\r\n"
      "| ChooChoo>                                                                    |\r\n"
      "|                                                                              |\r\n"
      "|                                                                              |\r\n"
      "+------------------------------------------------------------------------------+\r\n"
      // 4. Move the cursor to the command prompt position
      "\033[26;13H"
      // 5. Hide the cursor
      "\033[?25l";


// Single-text switch coordinates on screen
static const Point switch_status_coords[18] = {
   {15, 14}, {17, 16}, {19, 18},
   { 5,  9}, {19, 34}, {14, 24},
   {14, 36}, {12, 43}, { 7, 43},
   { 5, 33}, { 3, 18}, { 3, 11},
   { 5, 26}, { 5, 16}, {12, 16},
   {12, 26}, {12, 33}, {19, 26},
};
// Double-text switch coordinates on screen
static const Point special_switch_status_coords[4] = {
   /* 0x99 */ {9, 26},
   /* 0x9A */ {9, 33},
   /* 0x9B */ {8, 33},
   /* 0x9C */ {8, 26}
};

// Command prompt locations
static const Point cmd_left_coords{26, 13};
static const Point cmd_right_coords{26, 80};
static const Point result_left_coords{28, 3};
static const Point result_right_coords{28, 80};

// Idle time location
static const Point idle_coords{22, 14};

// Uptime location
static const Point uptime_coords{23, 22};

// Sensor readout locations
static const Point sensor_locations[5] = {
   {4, 51}, {7, 51}, {10, 51}, {13, 51}, {16, 51}
};
static const Point sensor_end_locations[5] = {
   {4, 80}, {7, 80}, {10, 80}, {13, 80}, {16, 80}
};
