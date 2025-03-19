#include "components.h"

#include <cctype>
#include <cstdio>

#include "framebuffer.h"

using namespace jinxes;

App::App(int height, int width) {
   fb0_ = new FrameBuffer(height, width);
   fb1_ = new FrameBuffer(height, width);
   cursor_fb_ = new FrameBuffer(1, 1);
   cursor_fb_->at(0, 0).attrs.invert = 1;
   cursor_fb_->at(0, 0).attrs.is_modifier = 1;
}

void App::render() {
   // Composite the children in-order
   for (auto& child : children_) {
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

Box::Box(App& app, int height, int width) : Component{app, height, width} {
   fb().at(0, 0) = Pixel::from_utf8("╭");
   fb().at(height-1, 0) = Pixel::from_utf8("╰");
   fb().at(0, width-1) = Pixel::from_utf8("╮");
   fb().at(height-1, width-1) = Pixel::from_utf8("╯");
   for(int i = 1; i < height-1; i++) {
      fb().at(i, 0) = Pixel::from_utf8("│");
      fb().at(i, width-1) = Pixel::from_utf8("│");
   }
   for(int i = 1; i < width-1; i++) {
      fb().at(0, i) = Pixel::from_utf8("─");
      fb().at(height-1, i) = Pixel::from_utf8("─");
   }
}

void Label::fmt_putchar(char c, void* d) {
   auto* ctx = reinterpret_cast<Label::fmt_putchar_data*>(d);
   // Skip characters if we're OOB
   if (!ctx->cursor.in_bounds(ctx->fb->dims())) return;
   // Otherwise, set the pixel to the character
   if (c == '\r') {
      ctx->cursor.x = 0;
   } else if (c == '\n') {
      ctx->cursor.y++;
   } else {
      ctx->fb->at(ctx->cursor).codepoint = (uint32_t)c;
      ctx->cursor.x++;
   }
}

int Label::printf(const char* fmt, ...) {
   // Call the printf function, with the fmt_putchar as the callback
   va_list args;
   va_start(args, fmt);
   const int ret = vfctprintf(Label::fmt_putchar, &cursor, fmt, args);
   va_end(args);
   return ret;
}

void TextBox::add(char c) {
   if (!is_enabled()) return;
   if (cur_ < len_ && std::isprint(c)) {
      buffer[cur_++] = c;
      buffer[cur_] = 0;
   }
}

void TextBox::del() {
   if (cur_ > 0 && is_enabled()) {
      buffer[cur_--] = 0;
      buffer[cur_] = 0;
   }
}

void TextBox::render() {
   Label::render();
   fb().clear();
   printf("%s", buffer);
   if (is_enabled()) {
      app().move_cursor(Point{cur_, 0} + position());
   }
}
