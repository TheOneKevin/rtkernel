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

   enum class SpecialKeyType {
      PRINTABLE,
      UNKNOWN,
      UP,
      DOWN,
      LEFT,
      RIGHT,
      BACKSPACE,
      ENTER,
      ESCAPE,
      PAGE_UP,
      PAGE_DOWN,
   };

   class App {
   public:
      App(int height, int width);
      DELETE_COPY(App);
      virtual ~App() {
         delete fb0_;
         delete fb1_;
         delete cursor_fb_;
      }

   public:
      /**
       * @brief Get the dimensions of the main framebuffer (i.e., the
       * coordinates of the lower-right corner).
       */
      Point dims() const { return fb0_->dims(); }

      /**
       * @brief Move the cursor to the new point.
       */
      void move_cursor(Point new_pos) {
         auto d = fb0_->dims();
         cursor_.x = std::clamp(new_pos.x, 0, d.x - 1);
         cursor_.y = std::clamp(new_pos.y, 0, d.y - 1);
      }

      /**
       * @brief Query where the application cursor is currently
       */
      Point cursor_pos() const { return cursor_; }

      /**
       * @brief Add a new component of type `T` whose constructor takes
       * in `Args` (minus the App argument, which is automatically passed)
       * and a unique name `name`.
       */
      template <typename T, typename... Args>
         requires std::is_base_of_v<Component, T>
      T& add(const char* name, Args&&... args) {
         auto p = std::make_unique<T>(*this, std::forward<Args>(args)...);
         T* q = p.get();
         children_.emplace_back(std::move(p));
         names_[name] = q;
         return *q;
      }

      /**
       * @brief Gets a component of type `T` and has the unique `name`.
       * Will return `nullptr` if no such component can be found.
       */
      template <typename T>
         requires std::is_base_of_v<Component, T>
      T& get(const char* name) {
         auto c = names_.find(name);
         if (c == names_.end()) return nullptr;
         return *dynamic_cast<T*>(*c);
      }

      /**
       * @brief Hook for user to notify the app of new key presses.
       */
      void notify_raw_char(char c);

      /**
       * @brief Hook for the user to manually render 1 frame of the app.
       */
      void render();

      /**
       * @brief ???
       */
      FrameBuffer& fb() { return *fb0_; }

   protected:
      /**
       * @brief Event handler for key press events. This takes the raw
       * characters from `notify_raw_char` and parses it. If `c == 0` then
       * consult `ty` to determine the kind of key press.
       */
      virtual void on_key_submit(char c, SpecialKeyType ty) = 0;

      /**
       * @brief Event handler for user to update the screen and/or app states
       * before the compositor is invoked. Called once per frame.
       */
      virtual void on_frame_render() = 0;

      /**
       * @brief Event handler invoked when the terminal window is resized
       * to `row` and `col`.
       */
      virtual void on_resize_request(int row, int col) = 0;

      /**
       * @brief Call this to resize the App window to `new_dims`
       */
      void resize_fb(Point new_dims);

      /**
       * @brief Call this to send the ESC code to determine the terminal size
       */
      void query_term_size() const;

   private:
      Point cursor_;
      std::vector<std::unique_ptr<Component>> children_;
      std::unordered_map<std::string, Component*> names_;
      FrameBuffer* fb0_;
      FrameBuffer* fb1_;
      FrameBuffer* cursor_fb_;
      struct Vt100ParserState {
      public:
         bool feed(App&, char c);
         bool done(App&);

      private:
         char buf[32];
         int pos = 0;
         bool munching = false;
      } vt100_{};
   };
} // namespace jinxes
