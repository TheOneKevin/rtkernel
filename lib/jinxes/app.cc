#include <cctype>
#include <charconv>
#include <cstdio>

#include "components.h"
#include "framebuffer.h"

using namespace jinxes;

App::App(int height, int width) : fb0_(nullptr), fb1_(nullptr) {
   cursor_fb_ = new FrameBuffer(1, 1);
   cursor_fb_->at(0, 0).attrs.invert = 1;
   cursor_fb_->at(0, 0).attrs.is_modifier = 1;
   resize_fb(Point{width, height});
}

void App::render() {
   // Trigger the frame render event
   on_frame_render();
   // Composite the children in-order
   for (auto& child : children_) {
      if (!child->visible()) continue;
      child->render();
      fb0_->composite(child->fb(), child->position());
   }
   fb0_->composite(*cursor_fb_, cursor_pos());
   // Render the buffer
   fb0_->render(*fb1_);
   std::fflush(stdout);
   // Flip the buffers fb0 <-> fb1 (so fb0 is always the current buffer)
   std::swap(fb0_, fb1_);
   // Clear the screen
   fb0_->clear();
}

void App::notify_raw_char(char c) {
   if (vt100_.feed(*this, c)) {
      // Do nothing, this will handle the event emission
   } else if (c == '\r' || c == '\n') {
      on_key_submit(0, SpecialKeyType::ENTER);
   } else if (c == 127 || c == 8) {
      on_key_submit(0, SpecialKeyType::BACKSPACE);
   } else if (std::isprint(c)) {
      on_key_submit(c, SpecialKeyType::PRINTABLE);
   } else {
      on_key_submit(c, SpecialKeyType::UNKNOWN);
   }
}

void App::resize_fb(Point new_dims) {
   delete fb0_;
   delete fb1_;
   std::printf("\033[?25l\033[2J\033[1;1H");
   fb0_ = new FrameBuffer(new_dims.y, new_dims.x);
   fb1_ = new FrameBuffer(new_dims.y, new_dims.x);
}

void App::query_term_size() const {
   std::printf("\e[1000;1000H\e[6n");
   std::fflush(stdout);
}

bool App::Vt100ParserState::feed(App& app, char c) {
   // If we're not started, decide if we should start
   if (!munching) {
      // If we see ESC, then start up the parser
      if (c == '\033') {
         munching = true;
         pos = 0;
         buf[pos++] = c;
         return true;
      }
      // Otherwise, this character is not for us
      return false;
   }
   // If we cannot munch anymore, then bail out and dump the buffer
   if (pos > sizeof(buf) - 1) {
      munching = false;
      app.notify_raw_char('^');
      app.notify_raw_char('[');
      for (int i = 1; i < pos; i++) app.notify_raw_char(buf[i]);
      return false;
   }
   // If we see a non '[' then we bail out
   if (pos == 1 && c != '[') {
      munching = false;
      return false;
   }
   // A single alphabet character terminates the escape sequence always
   if (std::isalpha(c) || c == '~') {
      buf[pos++] = c;
      munching = false;
      if (!done(app)) {
         // If it's an unknown sequence, then notify all the remaining
         for (int i = 1; i < pos; i++) {
            app.notify_raw_char(buf[i]);
         }
      }
      return true;
   }
   // Otherwise, munch this character and return
   buf[pos++] = c;
   return true;
}

bool App::Vt100ParserState::done(App& app) {
   // Need at least 3 characters to qualify
   if (pos < 3) return false;
   // First two should be ESC[
   if (!(buf[0] == '\033' && buf[1] == '[')) return false;
   char last = buf[pos - 1];
   // Check if it's arrow keys: "ESC[A/B/C/D" for up/down/right/left
   switch (last) {
      case 'A':
         app.on_key_submit(0, SpecialKeyType::UP);
         return true;
      case 'B':
         app.on_key_submit(0, SpecialKeyType::DOWN);
         return true;
      case 'C':
         app.on_key_submit(0, SpecialKeyType::RIGHT);
         return true;
      case 'D':
         app.on_key_submit(0, SpecialKeyType::LEFT);
         return true;
      case '~':
         if (pos < 4) return false;
         switch (buf[2]) {
            case '5':
               app.on_key_submit(0, SpecialKeyType::PAGE_UP);
               return true;
            case '6':
               app.on_key_submit(0, SpecialKeyType::PAGE_DOWN);
               return true;
         }
         return false;
      default:
         break;
   }
   // Otherwise, it might be a resize "ESC[<v>;<h>R"
   if (last == 'R') {
      // Find ';' and make sure there's enough room
      int semi_pos = 0;
      while (semi_pos < pos && buf[semi_pos] != ';') semi_pos++;
      if (semi_pos + 2 >= pos) return false;
      // Parse out <v> and <h>
      int rows, cols;
      if (std::from_chars(buf + 2, buf + semi_pos, rows).ec == std::errc::invalid_argument) {
         return false;
      }
      if (std::from_chars(buf + semi_pos + 1, buf + pos, cols).ec == std::errc::invalid_argument) {
         return false;
      }
      // Notify the app of the window size change
      app.on_resize_request(rows, cols);
      return true;
   }
   // Otherwise, we have no idea
   return false;
}
