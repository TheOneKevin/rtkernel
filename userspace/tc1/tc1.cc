#include "tc1.h"

#include "components.h"
#include "core/constants.h"

//===----------------------------------------------------------------------===//
// Sensor overlay
//===----------------------------------------------------------------------===//

class SensorOverlay : public Component {
public:
   SensorOverlay(App& app) : Component{app, get_track_ui_dims().y, get_track_ui_dims().x} {
      reset();
   }

   void reset() {
      auto [w, h] = dims();
      // Change all the pixels to be a modifier
      for (int i = 0; i < h; i++) {
         for (int j = 0; j < w; j++) {
            fb().at(i, j).attrs._ = 0;
            fb().at(i, j).attrs.is_modifier = 1;
         }
      }
   }

   void set_sensor_overlay(char bank, int sensor, int fg, int bg) {
      auto coords = get_coords_for_sensor(bank, sensor);
      highlight(coords, fg, bg);
   }

   void set_switch_overlay(int id, int fg, int bg) {
      auto coords = get_coords_for_switch(id);
      highlight(coords, fg, bg);
   }

private:
   /// @brief Highlight the coords (special data structure) with `fg` and
   /// `bg`. Specify a negative color to have it be unset.
   void highlight(const unsigned char* coords, int fg, int bg) {
      if (coords == nullptr) return;
      Pixel p{};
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
};

//===----------------------------------------------------------------------===//
// TC1
//===----------------------------------------------------------------------===//

enum class SelectMode { NONE, SWITCH, SENSOR };

class TC1 : public App {
private:
   Component* track;
   SensorOverlay* overlay;
   Label* status_lbl;
   Label* message_lbl;
   Label* selected_lbl;
   TextBox* cmd_input;
   int timestamp;
   uint64_t idle_runtime = 0;
   uint64_t total_runtime = 0;
   SelectMode select_mode;
   SensorId selected_sensor;
   int selected_switch;

public:
   TC1() : App{25, 80} {
      timestamp = 0;
      auto [w, h] = get_track_ui_dims();
      track = &add<Component>("track", get_track_ui_data(), h + 2, w + 2);
      overlay = &add<SensorOverlay>("overlay");
      status_lbl = &add<Label>("status_lbl", 2, 80);
      message_lbl = &add<Label>("message_lbl", 2, 80);
      selected_lbl = &add<Label>("selected_lbl", 2, 80);
      auto cmd_box = &add<Box>("cmd_box", 3, 80);
      auto cmd_caret = &add<Label>("cmd_caret", 1, 1);
      cmd_input = &add<TextBox>("cmd_input", 75);

      selected_sensor.idx = -1;
      selected_switch = -1;

      track->move_to(1, 1);
      status_lbl->move_to(16, 1);
      message_lbl->move_to(22, 1);
      selected_lbl->move_to(23, 1);
      cmd_input->move_to(19, 3);
      cmd_box->move_to(18, 0);
      cmd_caret->move_to(19, 1);
      cmd_caret->printf("> ");
      overlay->move_to(track->position());
      enter_select_mode(SelectMode::NONE);
   }

   void render() override;
   void handle_input(char c) override;
   void handle_escape_code(char c) override;

public:
   void update_timestamp(int time) {
      timestamp = time;
      render();
   }
   void update_idle(uint64_t idle, uint64_t total) {
      idle_runtime = idle;
      total_runtime = total;
   }
   void enter_select_mode(SelectMode mode) {
      select_mode = mode;
      if (mode == SelectMode::NONE) {
         cmd_input->enable();
      } else {
         cmd_input->disable();
      }
   }
   void message(const char* fmt, auto&&... args) {
      message_lbl->clear();
      message_lbl->printf(fmt, args...);
   }
};

//===----------------------------------------------------------------------===//
// TC1 logic
//===----------------------------------------------------------------------===//

static bool parse_command(char*);

void TC1::render() {
   status_lbl->clear();
   // Print the current cursor location on screen
   {
      char sensor_name[16];
      const auto cursor = cursor_pos();
      const SensorId sensor = get_sensor_at(cursor - track->position());
      const char sw = get_switch_at(cursor - track->position());
      if (sensor.idx > 0) {
         snprintf(sensor_name, 16, "sensor %c%d.%d", sensor.bank, sensor.idx, sensor.idx + 1);
      } else if (sw != 255) {
         snprintf(sensor_name, 16, "switch %d", sw);
      } else {
         snprintf(sensor_name, 16, "none");
      }
      status_lbl->printf("Cursor at: (%d, %d) %s ", cursor.x, cursor.y, sensor_name);
   }
   status_lbl->printf("\r\n");
   // Calculate the output the timestamp
   {
      char idle[30];
      uint64_t time_us = timestamp * core::KernelTickInterval;
      uint64_t time_s = time_us / 1_s;
      uint64_t time_100ms = (time_us % 1_s) / 1_ms;
      snprintf(idle, 30, "Uptime: %lu.%03lu", time_s, time_100ms);
      status_lbl->printf("%-27s", idle);
      
      // Total is technically the sum of both these runtimes
      uint64_t total = idle_runtime + total_runtime;
      // Calculate the fractional parts
      uint64_t perc = idle_runtime*10000 / total;
      uint64_t frac = perc % 100;
      snprintf(idle, 30, "%02ld.%02ld%% idle", perc / 100, frac);
      status_lbl->printf("%28s", idle);
   }
   // Display the selected sensor/switch
   {
      char sensor_name[16];
      const auto cursor = cursor_pos();
      if (selected_sensor.idx > 0) {
         snprintf(sensor_name, 16, "%c%d.%d", selected_sensor.bank, selected_sensor.idx,
                  selected_sensor.idx + 1);
         selected_lbl->printf("Selected sensor: %-6s", sensor_name);
      } else {
         selected_lbl->printf("Selected sensor: %-6s", "none");
      }
   }
   // Determine what mode we're in and do things
   switch (select_mode) {
      case SelectMode::SWITCH: {
         auto cursor = cursor_pos();
         auto switch_id = get_switch_at(cursor - track->position());
         overlay->reset();
         overlay->set_switch_overlay(switch_id, -1, 135);
         break;
      }
      default:
         break;
   }
   if (selected_sensor.idx >= 0) {
      overlay->set_sensor_overlay(selected_sensor.bank, selected_sensor.idx, -1, 135);
   }
   App::render();
}

void TC1::handle_input(char c) {
   if (c == '\r' || c == '\n') { // Enter
      switch (select_mode) {
         case SelectMode::NONE: {
            if (!parse_command(cmd_input->text())) {
               message("Invalid command!");
            }
            cmd_input->clear();
            break;
         }
         case SelectMode::SWITCH: {
            break;
         }
         case SelectMode::SENSOR: {
            selected_sensor = get_sensor_at(cursor_pos() - track->position());
            enter_select_mode(SelectMode::NONE);
            message("");
            break;
         }
         default:
            break;
      }
   } else if (c == 127 || c == 8) { // Backspace
      cmd_input->del();
   } else if (std::isprint(c)) { // Printable character
      cmd_input->add(c);
   }
}

void TC1::handle_escape_code(char c) {
   auto cursor = cursor_pos();
   switch (c) {
      // Arrow keys is A/B/C/D for up/down/right/left
      case 'A':
         cursor.y--;
         break;
      case 'B':
         cursor.y++;
         break;
      case 'C':
         cursor.x++;
         break;
      case 'D':
         cursor.x--;
         break;
      default:
         break;
   }
   // Move the cursor only when the text box is disabled
   if (select_mode != SelectMode::NONE) {
      move_cursor(cursor);
   }
}

//===----------------------------------------------------------------------===//
// Server event handler
//===----------------------------------------------------------------------===//

static TC1& app() {
   static TC1 app_{};
   return app_;
}

void HandleInput(char c) {
   static char seq[2]{0, 0};
   static bool handle_esc = false;
   static int seq_pos = 0;
   // user::log("%X\r\n", (int)c);
   if (handle_esc) {
      seq[seq_pos++] = c;
      if (seq_pos == 2) {
         handle_esc = false;
         if (seq[0] == '[') {
            app().handle_escape_code(seq[1]);
            seq[1] = 0;
            seq[0] = 0;
         }
      }
   } else if (c == 27) {
      handle_esc = true;
      seq_pos = 0;
   } else {
      app().handle_input(c);
   }
}

void HandleTimeUpdate(int time) {
   // Tell the app there's a new time
   app().update_timestamp(time);
}

void HandleIdleUpdate(uint64_t idle, uint64_t total) {
   // ...
   app().update_idle(idle, total);
}

App& GetTC1App() { return app(); }

//===----------------------------------------------------------------------===//
// Command parsing logic
//===----------------------------------------------------------------------===//

static bool parse_command(char* _) {
   char* pch;
   pch = strtok(_, " ");
   if (pch == NULL) return false;
   if (!strcmp(pch, "select")) {
      pch = strtok(NULL, " ");
      if (pch == NULL) return false;
      if (!strcmp(pch, "switch")) {
         app().enter_select_mode(SelectMode::SWITCH);
         app().message("Mode: Switch select - Press enter to select");
         return true;
      } else if (!strcmp(pch, "sensor")) {
         app().enter_select_mode(SelectMode::SENSOR);
         app().message("Mode: Switch sensor - Press enter to select");
         return true;
      }
      return false;
   } else if (!strcmp(pch, "stopat")) {
      pch = strtok(NULL, " ");
      if (pch == NULL) return false;
   }
   return false;
}
