#pragma once

#include <cxx/utility.h>

#include "app.h"
#include "framebuffer.h"

namespace jinxes {

   class Component {
   public:
      Component(App& app, int height, int width) : app_{app} {
         fb_ = new FrameBuffer(height, width); //
      }
      Component(App& app, const char* data, int height, int width) : app_{app} {
         fb_ = new FrameBuffer(data, height, width);
      }
      DELETE_COPY(Component);
      virtual ~Component() { delete fb_; }
      void enable() { enabled_ = true; }
      void disable() { enabled_ = false; }
      auto is_enabled() const { return enabled_; }
      /// @brief Returns the world coordinates of our upper-left corner
      auto position() const { return pos_; }
      /// @brief Move component to `where`
      void move_to(Point where) { pos_ = where; }
      /// @brief Move component to `row` and `col`
      void move_to(int row, int col) { pos_ = {col, row}; }
      /// @brief Returns the size of the component's frame buffer
      auto dims() const { return fb_->dims(); }
      /// @brief Resize the current component
      void resize(Point new_dims) {
         auto* new_fb = new FrameBuffer(new_dims.y, new_dims.x);
         if (new_fb) {
            delete fb_;
            fb_ = new_fb;
         }
      }
      bool visible() const { return visible_; }
      void hide() { visible_ = false; }
      void show() { visible_ = true; }
      FrameBuffer& fb() { return *fb_; }
      /// @brief Called every time the app's render() is called
      virtual void render() {}

   protected:
      App& app() { return app_; }

   private:
      FrameBuffer* fb_;
      App& app_;
      Point pos_{0, 0};
      bool enabled_ = true;
      bool visible_ = true;
   };

   class Box : public Component {
   public:
      Box(App& app, int height, int width);
   };

   class Label : public Component {
   public:
      Label(App& app, int height, int width) : Component{app, height, width} {
         cursor.fb = &fb();
         cursor.cursor = Point{0, 0};
      }
      // NOTE: The format string must not have any fancy UTF-8 stuff
      int printf(const char* fmt, ...);
      void render() override { cursor.cursor = {0, 0}; }
      void clear() {
         cursor.cursor = {0, 0};
         fb().clear();
      }
      void setattrs(PixelAttrs attrs) { cursor.attrs = attrs; }
      void setcursor(Point to) { cursor.cursor = to; }
      void putc(char c) { fmt_putchar(c, &cursor); }
      void putc(uint32_t cp) { fmt_putchar(cp, &cursor); }

   private:
      struct fmt_putchar_data {
         FrameBuffer* fb;
         Point cursor;
         PixelAttrs attrs;
      };
      static void fmt_putchar(char c, void* d) { fmt_putchar((uint32_t)c, d); }
      static void fmt_putchar(uint32_t, void*);
      fmt_putchar_data cursor;
   };

   class TextBox final : public Label {
   public:
      TextBox(App& app, int length) : Label{app, 1, length}, len_{length}, cur_{0} {
         buffer = new char[length + 1];
         std::memset(buffer, 0, length + 1);
      }
      ~TextBox() { delete[] buffer; }
      void render() override;
      void add(char c);
      void del();
      void clear() { buffer[0] = 0, cur_ = 0; }
      char* text() { return buffer; }

   private:
      int len_;
      char* buffer;
      char cur_ = 0;
   };

} // namespace jinxes
