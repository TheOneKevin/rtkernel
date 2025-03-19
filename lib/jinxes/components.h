#pragma once

#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "cxx/utility.h"
#include "framebuffer.h"

namespace jinxes {

   class Component;

   class App {
   public:
      App(int height, int width);
      DELETE_COPY(App);
      virtual ~App() {
         delete fb0_;
         delete fb1_;
         delete cursor_fb_;
      }
      Point dims() const { return fb0_->dims(); }
      void move_cursor(Point new_pos) {
         auto d = fb0_->dims();
         cursor_.x = std::clamp(new_pos.x, 0, d.x - 1);
         cursor_.y = std::clamp(new_pos.y, 0, d.y - 1);
      }
      Point cursor_pos() const { return cursor_; }

      template <typename T, typename... Args>
         requires std::is_base_of_v<Component, T>
      T& add(const char* name, Args&&... args) {
         auto p = std::make_unique<T>(*this, std::forward<Args>(args)...);
         T* q = p.get();
         children_.emplace_back(std::move(p));
         names_[name] = q;
         return *q;
      }

      template <typename T>
         requires std::is_base_of_v<Component, T>
      T& get(const char* name) {
         return *dynamic_cast<T*>(names_[name]);
      }

   public:
      virtual void render();

   private:
      Point cursor_;
      std::vector<std::unique_ptr<Component>> children_;
      std::unordered_map<std::string, Component*> names_;
      FrameBuffer* fb0_;
      FrameBuffer* fb1_;
      FrameBuffer* cursor_fb_;
   };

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
      auto position() const { return pos_; }
      void move_to(Point where) { pos_ = where; }
      void move_to(int row, int col) { pos_ = {col, row}; }
      auto dims() const { return fb_->dims(); }
      FrameBuffer& fb() { return *fb_; }
      virtual void render() {}

   protected:
      App& app() { return app_; }

   private:
      FrameBuffer* fb_;
      App& app_;
      Point pos_{0, 0};
      bool enabled_ = true;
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
      int printf(const char* fmt, ...);
      void render() override { cursor.cursor = {0, 0}; }
      void clear() {
         cursor.cursor = {0, 0};
         fb().clear();
      }

   private:
      struct fmt_putchar_data {
         FrameBuffer* fb;
         Point cursor;
      };
      static void fmt_putchar(char, void*);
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
