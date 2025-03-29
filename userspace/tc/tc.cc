#include "tc.h"

#include <jinxes/app.h>
#include <jinxes/components.h>

#include "components.h"
#include "core/constants.h"
#include "rpc_wrapper/interface.h"
#include "ui_objects.h"
#include "user/thread.h"

//===----------------------------------------------------------------------===//
// TC (Train Control)
//===----------------------------------------------------------------------===//

enum class SelectMode { NONE, SWITCH, SENSOR };

class TC : public App {
private:
   Component* track;
   TextBox* cmd_input;
   Label* cmd_msg_lbl;
   Label* time_and_idle_lbl;

   TrackLabelOverlay* track_labels_overlay;
   SwitchOverlay* switch_overlay;

   tick_t timestamp;
   uint64_t idle_runtime = 0;
   uint64_t total_runtime = 0;
   SelectMode select_mode;
   SensorId selected_sensor;
   int selected_switch;

public:
   TC() : App{40, 100} {
      timestamp = 0_ticks;
      auto [w, h] = UiObjectStore::inst().ui_dims();
      track = &add<Component>("track", UiObjectStore::inst().ui_data(), h + 2, w + 2);
      // Time and idle display
      {
         time_and_idle_lbl = &add<Label>("time_and_idle_lbl", 1, 80);
         time_and_idle_lbl->move_to(30, 10);
      }
      // Command prompt input control
      {
         auto st = UiObjectStore::inst().find_points("cmdL")[0];
         auto fn = UiObjectStore::inst().find_points("cmdR")[0];
         auto length = fn.x - st.x;
         cmd_input = &add<TextBox>("cmd_input", length);
         cmd_input->move_to(st);
         cmd_input->enable();
      }
      // All the overlay components
      {
         track_labels_overlay = &add<TrackLabelOverlay>("track_labels_overlay");
         switch_overlay = &add<SwitchOverlay>("switch_overlay", *track);
      }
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
   void update_track(rpc_wrapper::marklin::GlobalState s) {
      switch_overlay->on_switch_change(s.switches);
   }
   TrackLabelOverlay* get_track_labels() { return track_labels_overlay; }
};

//===----------------------------------------------------------------------===//
// TC logic
//===----------------------------------------------------------------------===//

static bool parse_command(char*);

void TC::on_frame_render() {
   // Calculate the output the timestamp
   {
      char buf[30];
      auto time_us = us_t(timestamp);
      uint64_t time_s = time_us / 1_s;
      uint64_t time_100ms = (time_us % 1_s) / 1_ms;
      snprintf(buf, 30, "Uptime: %lu.%03lu", time_s, time_100ms);
      time_and_idle_lbl->printf("%-38s", buf);
      // Total is technically the sum of both these runtimes
      uint64_t total = idle_runtime + total_runtime;
      // Calculate the fractional parts
      uint64_t perc = idle_runtime * 10000 / total;
      uint64_t frac = perc % 100;
      snprintf(buf, 30, "%02ld.%02ld%% idle", perc / 100, frac);
      time_and_idle_lbl->printf("%39s", buf);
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
                  // message("Invalid command!");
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

void HandleTrackUpdate(rpc_wrapper::marklin::GlobalState st) {
   // ...
   app().update_track(st);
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
         // app().enter_select_mode(SelectMode::SWITCH);
         // app().message("Mode: Switch select - Press enter to select");
         return true;
      } else if (!strcmp(pch, "sensor")) {
         // app().enter_select_mode(SelectMode::SENSOR);
         // app().message("Mode: Switch sensor - Press enter to select");
         return true;
      }
      return false;
   } else if (!strcmp(pch, "stopat")) {
      pch = strtok(NULL, " ");
      if (pch == NULL) return false;
   } else if (!strcmp(pch, "quit") || !strcmp(pch, "q")) {
      user::thread::exit();
   } else if (!strcmp(pch, "show")) {
      pch = strtok(NULL, " ");
      if (pch == NULL) return false;
      if (!strcmp(pch, "switches")) {
         app().get_track_labels()->show_switches();
         return true;
      } else if (!strcmp(pch, "sensors")) {
         app().get_track_labels()->show_sensors();
         return true;
      } else if (!strcmp(pch, "exits")) {
         app().get_track_labels()->show_exits();
         return true;
      } else if (!strcmp(pch, "none")) {
         app().get_track_labels()->reset();
         return true;
      }
   }
   return false;
}
