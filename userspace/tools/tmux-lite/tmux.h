#pragma once

#include <jinxes/components.h>

#include <memory>

#include "cxx/utility.h"
#include "jinxes/app.h"
#include "jinxes/framebuffer.h"
#include "rpc_wrapper/interface.h"

namespace tmux {
   class Panel;
   class PanelNode;
   class PanelSplitNode;
   using jinxes::Point;
   using jinxes::Rect;

   class Tmux final : public jinxes::App {
   private:
      std::unique_ptr<tmux::PanelSplitNode> root_;
      jinxes::TextBox* cmd_input;
      jinxes::Label* cmd_bar;

   public:
      Tmux();
      static Tmux& inst();
      rpc_wrapper::ns::Task current_pts() const;
      void on_new_panel(Panel*, rpc_wrapper::ns::Task);
      void on_panel_stdout(int, char c);
      void on_enter_cmd_mode();
      bool is_capturing_input() const { return is_capturing_input_; }
      void resize();

   protected:
      void on_key_submit(char c, jinxes::SpecialKeyType ty) override;
      void on_frame_render() override;
      void on_resize_request(int row, int col) override;
      void on_cmd_msg(const char* msg) { cmd_bar->printf("%-300s", msg); }
      void on_exit_cmd_mode();

   private:
      Panel* selected_panel_;
      bool in_cmd_mode_;
      bool in_winsel_mode_;
      bool in_scroll_mode_;
      bool is_capturing_input_;
      std::unordered_map<int, Panel*> panels_;
   };

   /**
    * @brief
    *
    */
   class PanelNode {
   public:
      enum class Type { LeftRight, TopBottom, Root, Leaf };
      PanelNode(PanelSplitNode* parent, Type ty) : ty{ty}, parent_{parent} {}
      virtual ~PanelNode() = default;
      virtual void render(jinxes::FrameBuffer&, Point, Rect) = 0;
      auto parent() { return parent_; }
      auto type() const { return ty; }

   protected:
      Type ty;
      PanelSplitNode* parent_;
   };

   /**
    * @brief
    *
    */
   class PanelSplitNode final : public PanelNode {
   public:
      PanelSplitNode(Tmux&);
      PanelSplitNode(PanelSplitNode* parent, bool vertical);
      PanelSplitNode(PanelSplitNode* parent, std::unique_ptr<Panel>&& l, std::unique_ptr<Panel>&& r,
                     bool vertical);
      void render(jinxes::FrameBuffer&, Point, Rect) override;
      Panel& root();
      PanelNode* left() { return left_or_top.get(); }
      PanelNode* right() { return right_or_bottom.get(); }
      PanelNode* top() { return left_or_top.get(); }
      PanelNode* bottom() { return right_or_bottom.get(); }

   private:
      friend class Panel;
      void split(Panel* who, bool vertical);
      int ratio = 50;
      std::unique_ptr<PanelNode> left_or_top;
      std::unique_ptr<PanelNode> right_or_bottom;
   };

   /**
    * @brief
    *
    */
   class Panel final : public PanelNode {
      static constexpr int ScrollbackHeight = 1024;
      static constexpr int MaxWidth = 100;
      static int global_id;
      friend class PanelSplitNode;

   private:
      /**
       * @brief
       * Encapsulates all the state needed to draw a scrollable window.
       */
      struct Window {
      public:
         Window() = default;
         DELETE_COPY(Window);
         DELETE_MOVE(Window);
         void move_cursor(Point);
         void clear(Rect);
         void clear() { fb_.clear(); }
         auto cursor() const { return cursor_; }
         auto local_cursor() const { return cursor_ - bounds_.min(); }
         jinxes::Pixel& at() { return fb_.at(cursor_); }
         void render(jinxes::FrameBuffer&, Point, Rect);
         auto bounds() const { return bounds_; }
         auto const& fb() const { return fb_; }

      private:
         jinxes::FrameBuffer fb_{ScrollbackHeight, MaxWidth};
         jinxes::PixelAttrs cursor_attr_{};
         Point cursor_{};
         Rect bounds_{{0, 0}, {0, 0}};
      };

   public: // Public API here
      enum class Dir { Up, Down, Left, Right };
      Panel(Tmux&, PanelSplitNode*);
      void on_raw_char(char c);
      void render(jinxes::FrameBuffer&, Point, Rect) override;
      void split(bool vertical) { parent_->split(this, vertical); }
      auto id() const { return id_; }
      auto pts() const { return pts_; }
      Panel* get_panel(Dir);
      Point global_cursor() const { return global_pos_ + win_.local_cursor(); }
      void on_scroll_start();
      void on_scroll(Point delta);
      void on_scroll_end();
      auto win_height() const { return win_.bounds().height(); }

   private: // Private helper functions here
      /// @brief Helper function to find the leaf node in the direction `dir`
      Panel* find_leaf_in_direction(PanelNode* node, Dir dir);

   private: // Private panel state here
      Window win_;
      bool is_scrolling_;
      Rect scroll_bounds_;
      Point global_pos_;
      int id_;
      rpc_wrapper::ns::Task pts_;

   private: // VT100 and UTF-8 parsing logic here
      struct Utf8ParserState {
      public:
         bool feed(Panel&, char c);
         void done(Panel&);

      private:
         char buf[4];
         int remaining = 0;
      } utf8_{};
      struct Vt100ParserState {
      public:
         bool feed(Panel&, char c);
         void done(Panel&);

      private:
         char buf[64];
         int pos = 0;
         bool munching = false;
         bool wait_for_alpha = false;
      } vt100_{};
   };

} // namespace tmux
