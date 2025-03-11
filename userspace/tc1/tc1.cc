#include "tc1.h"

class TC1 : public App {
private:
   Component* track;
   Label* status_lbl;
   TextBox* cmd_input;
   int timestamp;

public:
   TC1() : App{25, 80} {
      timestamp = 0;
      auto [w, h] = get_track_ui_dims();
      track = &add<Component>("track", get_track_ui_data(), h + 2, w + 2);
      status_lbl = &add<Label>("status_lbl", 2, 80);
      cmd_input = &add<TextBox>("cmd_input", 30);
      track->move_to(1, 1);
      status_lbl->move_to(15, 1);
      cmd_input->move_to(17, 1);
      cmd_input->disable();
   }

   void render() override {
      auto cursor = cursor_pos();
      status_lbl->clear();
      char sensor_name[16];
      SensorId sensor = get_sensor_at(cursor_pos() - track->position());
      char sw = get_switch_at(cursor_pos() - track->position());
      if (sensor.idx > 0) {
         sprintf(sensor_name, "sensor %c%d.%d", sensor.bank, sensor.idx, sensor.idx + 1);
      } else if (sw != 255) {
         sprintf(sensor_name, "switch %d", sw);
      } else {
         sprintf(sensor_name, "none");
      }

      status_lbl->printf("Cursor at: (%d, %d)\r\n", cursor.x, cursor.y);
      status_lbl->printf("Selected %s ", sensor_name);
      status_lbl->printf("Timestamp: %d", timestamp);
      App::render();
   }

   void handle_input(char c) override {
      if (c == '\r' || c == '\n') { // Enter
         cmd_input->clear();
      } else if (c == 127 || c == 8) { // Backspace
         cmd_input->del();
      } else if (std::isprint(c)) { // Printable character
         cmd_input->add(c);
      }
      render();
   }

   void handle_escape_code(char c) override {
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
      if (!cmd_input->is_enabled()) {
         move_cursor(cursor);
         render();
      }
   }

public:
   void update_timestamp(int time) {
      timestamp = time;
      render();
   }
};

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

void HandleIdleUpdate(int percent, int decimal) {
   //
}

App& GetTC1App() { return app(); }
