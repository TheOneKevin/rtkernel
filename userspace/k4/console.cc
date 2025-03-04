
#include <cxx/sprintf.h>
#include <cxx/string.h>

#include "interface.h"
#include "ui_data.h"

using namespace user;

static rpc::client io_server{tid_t::INVALID};
static rpc::client display{tid_t::INVALID};
static rpc::client train_ctrl{tid_t::INVALID};

static char cmd_buffer[128];
static int cmd_buffer_idx = 0;

static inline bool is_delete(int ch) { return ch == 8 || ch == 127; }

static void update_switch(uint8_t sw, char direction) {
   DisplayPayload payload{.buffer{}};
   LineBufferBuilder builder{(uint8_t *)&payload.buffer, sizeof(payload.buffer)};

   if (sw < 0x99) {
      builder.moveCursor(switch_status_coords[sw - 1]);
   } else {
      builder.moveCursor(special_switch_status_coords[sw - 0x99]);
   }
   builder.add(direction);
   builder.finalize();
   display.invoke<NotifyDisplay>(payload);
   builder.reset();
}

static void parse_and_run_cmd() {
   const char *delim = " ";
   char *cmd = cmd_buffer;

   char result_buf[64] = {0};
   const char *result_buf_ptr;

   DisplayPayload payload{.buffer{}};
   LineBufferBuilder builder{(uint8_t *)&payload.buffer, sizeof(payload.buffer)};
   const char *action = std::strtok(cmd, delim);

   if (std::strcmp(action, "tr") == 0) {
      char *train_str = std::strtok(nullptr, delim);
      char *speed_str = std::strtok(nullptr, delim);

      if (!train_str || !speed_str) {
         result_buf_ptr = "Invalid command. Guess you want: tr <train> <speed>";
         goto done;
      }

      int train = std::atoi(train_str);
      int speed = std::atoi(speed_str);

      if (train < 0 || train > 255) {
         result_buf_ptr = "Invalid train number";
         goto done;
      }

      if (speed < 0 || speed > 15) {
         result_buf_ptr = "Invalid speed. Must be between 0 and 15";
         goto done;
      }

      train_ctrl.invoke<SetTrainSpeed>((uint8_t)train, (uint8_t)speed);
      int len = std::sprintf(result_buf, "Set train %d speed to %d", train, speed);
      result_buf[len] = '\0';
      result_buf_ptr = result_buf;

   } else if (std::strcmp(action, "rv") == 0) {
      char *train_str = std::strtok(nullptr, delim);
      if (!train_str) {
         result_buf_ptr = "Invalid command. Guess you want: rv <train>";
         goto done;
      }

      int train = std::atoi(train_str);
      if (train < 0 || train > 255) {
         result_buf_ptr = "Invalid train number";
         goto done;
      }

      train_ctrl.invoke<ReverseTrain>((uint8_t)train);
      int len = std::sprintf(result_buf, "Reversed train %d", train);
      result_buf[len] = '\0';
      result_buf_ptr = result_buf;

   } else if (std::strcmp(action, "sw") == 0) {
      char *sw_str = std::strtok(nullptr, delim);
      char *dir_str = std::strtok(nullptr, delim);

      if (!sw_str || !dir_str) {
         result_buf_ptr = "Invalid command. Guess you want: sw <switch> <dir>";
         goto done;
      }

      int sw = std::atoi(sw_str);

      if (sw < 0 || sw > 255) {
         result_buf_ptr = "Invalid switch number";
         goto done;
      }

      // if first letter is lower case, convert to capital
      if (dir_str[0] >= 'a' && dir_str[0] <= 'z') {
         dir_str[0] -= 32;
      }

      if (std::strlen(dir_str) != 1 || (dir_str[0] != 'S' && dir_str[0] != 'C')) {
         result_buf_ptr = "Invalid direction. Must be 'S' or 'C'";
         goto done;
      }

      train_ctrl.invoke<SetSwitch>((uint8_t)sw, dir_str[0]);
      int len = std::sprintf(result_buf, "Set switch %d to %c", sw, dir_str[0]);
      result_buf[len] = '\0';
      result_buf_ptr = result_buf;
      update_switch(sw, dir_str[0]);

   } else if (std::strcmp(action, "stop") == 0) {
      train_ctrl.invoke<Stop>();
      result_buf_ptr = "Stopped all trains";

   } else {
      result_buf_ptr = "Unknown command";
   }

done:
   builder.moveCursor(result_left_coords);
   builder.clearLine();
   builder.add(result_buf_ptr);
   builder.moveCursor(result_right_coords);
   builder.add('|');
   builder.finalize();
   display.invoke<NotifyDisplay>(payload);
   builder.reset();
}

static void process_cmd() {
   DisplayPayload payload{.buffer{}};
   LineBufferBuilder builder{(uint8_t *)&payload.buffer, sizeof(payload.buffer)};
   Point cursor_pos = cmd_left_coords;
   bool do_parse = false;

   // Fake a curosr
   builder.moveCursor(cursor_pos);
   builder.add('_');
   builder.finalize();
   display.invoke<NotifyDisplay>(payload);
   builder.reset();

   while (true) {
      char ch = io_server.invoke<Getc>(CONSOLE);

      if (ch == '\r' || ch == '\n') {
         // Ignore empty command
         if (cmd_buffer_idx == 0) continue;

         cmd_buffer[cmd_buffer_idx] = '\0';
         cmd_buffer_idx = 0;
         builder.moveCursor(cmd_left_coords);
         builder.clearLine();
         builder.moveCursor(cmd_right_coords);
         builder.add('|');
         cursor_pos = cmd_left_coords;
         do_parse = true;

      } else if (is_delete(ch) && cmd_buffer_idx > 0) {
         cmd_buffer[--cmd_buffer_idx] = '\0';
         builder.moveCursor(cursor_pos);
         builder.add(" \b\b_");
         cursor_pos.col--;

      } else if (std::isprint(ch) && cursor_pos.col < cmd_right_coords.col - 1) {
         cmd_buffer[cmd_buffer_idx++] = ch;
         builder.moveCursor(cursor_pos);
         builder.add(ch);
         cursor_pos.col++;

         // Only show the fake cursor when we don't reach the end
         if (cursor_pos.col < cmd_right_coords.col - 1) {
            builder.add('_');
         }

      } else {
         continue;
      }

      builder.finalize();
      display.invoke<NotifyDisplay>(payload);
      builder.reset();

      if (do_parse) {
         parse_and_run_cmd();
         do_parse = false;
      }
   }
}

void main() {
   // Get name server from initd
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};

   // Get IO server from the name server
   tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   io_server.set_tid(io_tid);

   // Get Display from the name server
   tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   display.set_tid(display_tid);

   // Get TrainCtrl from the name server
   tid_t train_ctrl_tid = name_server.invoke<WhoIs>(TrainCtrlName);
   train_ctrl.set_tid(train_ctrl_tid);

   process_cmd();
}
