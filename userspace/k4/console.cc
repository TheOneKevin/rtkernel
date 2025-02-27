
#include <cxx/sprintf.h>
#include <cxx/string.h>

#include "interface.h"

using namespace user;

static rpc::client io_server{tid_t::INVALID};
static rpc::client display{tid_t::INVALID};
static rpc::client train_ctrl{tid_t::INVALID};

static char cmd_buffer[128];
static int cmd_buffer_idx = 0;

static inline bool is_delete(int ch) { return ch == 8 || ch == 127; }

static inline bool is_printable(int ch) { return ch >= 32 && ch <= 126; }

static void read_cmd() {
   while (true) {
      char ch = io_server.invoke<Getc>(CONSOLE);

      if (ch == '\r' || ch == '\n') {
         cmd_buffer[cmd_buffer_idx] = '\0';
         cmd_buffer_idx = 0;
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Prompt,
               .console{ch},
         });
         return;

      } else if (is_delete(ch) && cmd_buffer_idx > 0) {
         cmd_buffer[--cmd_buffer_idx] = '\0';
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Prompt,
               .console{"\b \b"},
         });

      } else if (is_printable(ch)) {
         cmd_buffer[cmd_buffer_idx++] = ch;
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Prompt,
               .console{ch},
         });
      }
   }
}

static void parse_and_run_cmd() {
   const char *delim = " ";
   char *cmd = cmd_buffer;

   const char *action = cxx::strtok(cmd, delim);
   if (cxx::strcmp(action, "tr") == 0) {
      char *train_str = cxx::strtok(nullptr, delim);
      char *speed_str = cxx::strtok(nullptr, delim);
      int train = cxx::atoi(train_str);
      int speed = cxx::atoi(speed_str);

      if (train < 0 || train > 255) {
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Result,
               .console{"Invalid train number"},
         });
         return;
      }

      if (speed < 0 || speed > 15) {
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Result,
               .console{"Invalid speed"},
         });
         return;
      }

      train_ctrl.invoke<SetTrainSpeed>((uint8_t)train, (uint8_t)speed);

      auto event = DisplayEvent{
            .type = DisplayType::Result,
            .console{},
      };
      cxx::sprintf(event.console, "Set train %d speed to %d", train, speed);
      display.invoke<NotifyDisplay>(event);

   } else if (cxx::strcmp(action, "rv") == 0) {
      char *train_str = cxx::strtok(nullptr, delim);
      int train = cxx::atoi(train_str);

      if (train < 0 || train > 255) {
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Result,
               .console{"Invalid train number"},
         });
         return;
      }

      train_ctrl.invoke<ReverseTrain>((uint8_t)train);

      auto event = DisplayEvent{
            .type = DisplayType::Result,
            .console{},
      };
      cxx::sprintf(event.console, "Reversed train %d", train);
      display.invoke<NotifyDisplay>(event);

   } else if (cxx::strcmp(action, "sw") == 0) {
      char *sw_str = cxx::strtok(nullptr, delim);
      char *dir_str = cxx::strtok(nullptr, delim);
      int sw = cxx::atoi(sw_str);

      if (sw < 0 || sw > 255) {
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Result,
               .console{"Invalid switch number"},
         });
         return;
      }

      // if first letter is lower case, convert to capital
      if (dir_str[0] >= 'a' && dir_str[0] <= 'z') {
         dir_str[0] -= 32;
      }

      if (cxx::strlen(dir_str) != 1 || (dir_str[0] != 'S' && dir_str[0] != 'C')) {
         display.invoke<NotifyDisplay>(DisplayEvent{
               .type = DisplayType::Result,
               .console{"Invalid direction. Must be: 'S(s)' or 'C(c)'"},
         });
         return;
      }

      train_ctrl.invoke<SetSwitch>((uint8_t)sw, dir_str[0]);

      auto event = DisplayEvent{
            .type = DisplayType::Result,
            .console{},
      };
      cxx::sprintf(event.console, "Set switch %d to %c", sw, dir_str[0]);
      display.invoke<NotifyDisplay>(event);

   } else if (cxx::strcmp(action, "stop") == 0) {
      train_ctrl.invoke<Stop>();
      display.invoke<NotifyDisplay>(DisplayEvent{
            .type = DisplayType::Result,
            .console{"Stopped all trains"},
      });

   } else {
      display.invoke<NotifyDisplay>(DisplayEvent{
            .type = DisplayType::Result,
            .console{"Invalid command"},
      });
   }
}

void main() {
   // Get name server from initd
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};

   // Get IO server from the name server
   // tid_t io_tid = name_server.invoke<WhoIs>(IOServerName);
   tid_t io_tid = name_server.invoke<WhoIs>(TaskName{"iod"});
   io_server.set_tid(io_tid);

   // Get Display from the name server
   // tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   tid_t display_tid = name_server.invoke<WhoIs>(TaskName{"display"});
   display.set_tid(display_tid);

   // Get TrainCtrl from the name server
   // tid_t train_ctrl_tid = name_server.invoke<WhoIs>(TrainCtrlName);
   tid_t train_ctrl_tid = name_server.invoke<WhoIs>(TaskName{"train_ctrl"});
   train_ctrl.set_tid(train_ctrl_tid);

   while (true) {
      read_cmd();
      parse_and_run_cmd();
   }
}
