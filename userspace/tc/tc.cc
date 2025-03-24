#include "tc.h"

#include <jinxes/app.h>
#include <jinxes/components.h>

#include "components.h"
#include "core/constants.h"
#include "ui_objects.h"

//===----------------------------------------------------------------------===//
// TC (Train Control)
//===----------------------------------------------------------------------===//

enum class SelectMode { NONE, SWITCH, SENSOR };

class TC : public App {
private:
   Component* track;
   SensorOverlay* overlay;
   Label* status_lbl;
   Label* message_lbl;
   Label* selected_lbl;
   TextBox* cmd_input;
   tick_t timestamp;
   uint64_t idle_runtime = 0;
   uint64_t total_runtime = 0;
   SelectMode select_mode;
   SensorId selected_sensor;
   int selected_switch;

public:
   TC() : App{25, 80} {
      timestamp = 0_ticks;
      auto [w, h] = UiObjectStore::inst().ui_dims();
      track = &add<Component>("track", UiObjectStore::inst().ui_data(), h + 2, w + 2);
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

protected:
   void on_frame_render() override;
   void on_key_submit(char, SpecialKeyType) override;
   void on_resize_request(int, int) override {}

public:
   void update_timestamp(tick_t time) {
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
// TC logic
//===----------------------------------------------------------------------===//

static bool parse_command(char*);

void TC::on_frame_render() {
   status_lbl->clear();
   // Print the current cursor location on screen
   {
      // char sensor_name[16];
      // const auto cursor = cursor_pos();
      // const SensorId sensor = get_sensor_at(cursor - track->position());
      // const char sw = get_switch_at(cursor - track->position());
      // if (sensor.idx > 0) {
      //    snprintf(sensor_name, 16, "sensor %c%d.%d", sensor.bank, sensor.idx, sensor.idx + 1);
      // } else if (sw != 255) {
      //    snprintf(sensor_name, 16, "switch %d", sw);
      // } else {
      //    snprintf(sensor_name, 16, "none");
      // }
      // status_lbl->printf("Cursor at: (%d, %d) %s ", cursor.x, cursor.y, sensor_name);
   }
   status_lbl->printf("\r\n");
   // Calculate the output the timestamp
   {
      char idle[30];
      auto time_us = us_t(timestamp);
      uint64_t time_s = time_us / 1_s;
      uint64_t time_100ms = (time_us % 1_s) / 1_ms;
      snprintf(idle, 30, "Uptime: %lu.%03lu", time_s, time_100ms);
      status_lbl->printf("%-27s", idle);

      // Total is technically the sum of both these runtimes
      uint64_t total = idle_runtime + total_runtime;
      // Calculate the fractional parts
      uint64_t perc = idle_runtime * 10000 / total;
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
         // auto cursor = cursor_pos();
         // auto switch_id = get_switch_at(cursor - track->position());
         // overlay->reset();
         // overlay->highlight_switch(switch_id, -1, 135);
         break;
      }
      default:
         break;
   }
   if (selected_sensor.idx >= 0) {
      overlay->highlight_sensor(selected_sensor.bank, selected_sensor.idx, -1, 135);
   }
}

void TC::on_key_submit(char c, SpecialKeyType ty) {
   auto cursor = cursor_pos();
   switch (ty) {
      case SpecialKeyType::PRINTABLE: {
         cmd_input->add(c);
         break;
      }
      case SpecialKeyType::UP: {
         cursor.y--;
         break;
      }
      case SpecialKeyType::DOWN: {
         cursor.y++;
         break;
      }
      case SpecialKeyType::LEFT: {
         cursor.x--;
         break;
      }
      case SpecialKeyType::RIGHT: {
         cursor.x++;
         break;
      }
      case SpecialKeyType::BACKSPACE: {
         cmd_input->del();
         break;
      }
      case SpecialKeyType::ENTER: {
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
               // selected_sensor = get_sensor_at(cursor_pos() - track->position());
               // enter_select_mode(SelectMode::NONE);
               // message("");
               break;
            }
            default:
               break;
         }
         break;
      }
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

static TC& app() {
   static TC app_{};
   return app_;
}

void HandleInput(char c) {
   // ...
   app().notify_raw_char(c);
}

void HandleTimeUpdate(tick_t time) {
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
