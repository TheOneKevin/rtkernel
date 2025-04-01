#include "tmux.h"

#include <jinxes/components.h>
#include <jinxes/framebuffer.h>
#include <user/rpc.h>
#include <user/services.h>

#include <algorithm>
#include <cassert>
#include <memory>
#include <stdexcept>

#include "jinxes/app.h"
#include "rpc_wrapper/interface.h"
#include "user/rpc.h"
#include "user/thread.h"

using namespace tmux;

int Panel::global_id = 0;

//===----------------------------------------------------------------------===//
// Tmux class
//===----------------------------------------------------------------------===//

Tmux::Tmux() : jinxes::App(1, 1) {
   auto p = std::make_unique<tmux::PanelSplitNode>(*this);
   root_ = std::move(p);
   selected_panel_ = &root_->root();
   in_cmd_mode_ = false;
   in_winsel_mode_ = false;
   in_scroll_mode_ = false;
   cmd_bar = &add<jinxes::Label>("cmd_bar", 1, 300);
   cmd_bar->setattrs(jinxes::PixelAttrs{.invert = 1, .is_modifier = 0});
   cmd_bar->hide();
   resize();
}

void Tmux::on_frame_render() {
   root_->render(fb(), Point{0, 0}, Rect{dims() - Point{0, 1}});
   move_cursor(selected_panel_->global_cursor());
}

void Tmux::resize() {
   is_capturing_input_ = true;
   query_term_size();
}

void Tmux::on_key_submit(char c, jinxes::SpecialKeyType ty) {
   using Dir = Panel::Dir;
   switch (ty) {
      case jinxes::SpecialKeyType::PRINTABLE:
         switch (c) {
            case 'v':
               selected_panel_->split(false);
               on_exit_cmd_mode();
               break;
            case 'h':
               selected_panel_->split(true);
               on_exit_cmd_mode();
               break;
            case 'w':
               in_winsel_mode_ = true;
               break;
            case 'r':
               resize();
               break;
            case 's':
               selected_panel_->on_scroll_start();
               in_scroll_mode_ = true;
               break;
            case 'q':
               user::thread::exit(0);
         }
         break;
      case jinxes::SpecialKeyType::UP:
         if (in_winsel_mode_) {
            selected_panel_ = selected_panel_->get_panel(Dir::Up);
         } else if (in_scroll_mode_) {
            selected_panel_->on_scroll({0, -1});
         }
         break;
      case jinxes::SpecialKeyType::DOWN:
         if (in_winsel_mode_) {
            selected_panel_ = selected_panel_->get_panel(Dir::Down);
         } else if (in_scroll_mode_) {
            selected_panel_->on_scroll({0, 1});
         }
         break;
      case jinxes::SpecialKeyType::LEFT:
         if (in_winsel_mode_) {
            selected_panel_ = selected_panel_->get_panel(Dir::Left);
         } else if (in_scroll_mode_) {
            selected_panel_->on_scroll({-1, 0});
         }
         break;
      case jinxes::SpecialKeyType::RIGHT:
         if (in_winsel_mode_) {
            selected_panel_ = selected_panel_->get_panel(Dir::Right);
         } else if (in_scroll_mode_) {
            selected_panel_->on_scroll({1, 0});
         }
         break;
      case jinxes::SpecialKeyType::PAGE_UP:
         if (in_scroll_mode_) {
            selected_panel_->on_scroll({0, -selected_panel_->win_height()});
         }
         break;
      case jinxes::SpecialKeyType::PAGE_DOWN:
         if (in_scroll_mode_) {
            selected_panel_->on_scroll({0, selected_panel_->win_height()});
         }
         break;
      case jinxes::SpecialKeyType::ENTER:
         on_exit_cmd_mode();
         break;
      default:
         break;
   }
   if (in_winsel_mode_) {
      on_cmd_msg("Window select mode. Use arrow keys to navigate. Enter to exit.");
   } else if (in_scroll_mode_) {
      on_cmd_msg("Scroll mode. Use arrow or page keys to navigate. Enter to exit.");
   }
}

void Tmux::on_resize_request(int row, int col) {
   on_exit_cmd_mode();
   resize_fb(Point{col, row});
   cmd_bar->move_to(row - 1, 0);
   render();
}

void Tmux::on_enter_cmd_mode() {
   in_cmd_mode_ = true;
   is_capturing_input_ = true;
   on_cmd_msg(
         "Command mode: [hv] split [r] reload [s] scroll [w] window select [Enter] confirm [q] "
         "quit");
   cmd_bar->show();
}

void Tmux::on_exit_cmd_mode() {
   in_cmd_mode_ = false;
   in_winsel_mode_ = false;
   in_scroll_mode_ = false;
   is_capturing_input_ = false;
   selected_panel_->on_scroll_end();
   cmd_bar->hide();
}

void Tmux::on_panel_stdout(int panel, char c) {
   auto it = panels_.find(panel);
   if (it != panels_.end()) {
      it->second->on_raw_char(c);
   }
}

void Tmux::on_new_panel(Panel* node, rpc_wrapper::ns::Task pts) {
   panels_[node->id()] = node;
   {
      user::thread::args args{};
      args.putarg("__panel_notifier");
      args.putarg(std::to_string(node->id()).c_str());
      args.putarg(std::to_string(pts.channel).c_str());
      args.putarg(std::to_string(int64_t(pts.id)).c_str());
      user::thread::create(9, user::thread::current_name(), args);
   }
   {
      user::rpc::client pts_client{pts.id};
      auto pts_name = pts_client.invoke<rpc_wrapper::pts::Name>(pts.channel);
      user::thread::args args{};
      args.set_stdio(pts_name.name);
      user::thread::create(11, "bin/sh", args);
   }
}

rpc_wrapper::ns::Task Tmux::current_pts() const { return selected_panel_->pts(); }

Tmux& Tmux::inst() {
   static Tmux tmux{};
   return tmux;
}

//===----------------------------------------------------------------------===//
// PanelSplitNode class
//===----------------------------------------------------------------------===//

PanelSplitNode::PanelSplitNode(Tmux& tmux) : PanelNode(nullptr, Type::Root) {
   left_or_top = std::make_unique<Panel>(tmux, this);
   right_or_bottom = nullptr;
}

PanelSplitNode::PanelSplitNode(PanelSplitNode* parent, bool vertical)
      : PanelSplitNode(parent, std::make_unique<Panel>(Tmux::inst(), this),
                       std::make_unique<Panel>(Tmux::inst(), this), vertical) {}

PanelSplitNode::PanelSplitNode(PanelSplitNode* parent, std::unique_ptr<Panel>&& l,
                               std::unique_ptr<Panel>&& r, bool vertical)
      : PanelNode(parent, vertical ? Type::TopBottom : Type::LeftRight),
        left_or_top{std::move(l)},
        right_or_bottom{std::move(r)} {}

Panel& PanelSplitNode::root() {
   if (ty == Type::Root) {
      auto ptr = dynamic_cast<Panel*>(left_or_top.get());
      if (ptr != nullptr) {
         return *ptr;
      }
   }
   throw std::runtime_error{"Tried to get root panel of non-root node"};
}

void PanelSplitNode::render(jinxes::FrameBuffer& fb, Point origin, Rect bounds) {
   switch (ty) {
      case Type::Root: {
         left_or_top->render(fb, origin, bounds);
      } break;
      case Type::LeftRight: {
         const int left_wd = (bounds.width() - 1) * ratio / 100;
         const auto left_pt = origin;
         const int right_wd = bounds.width() - 1 - left_wd;
         const auto right_pt = origin + Point{left_wd + 1, 0};
         left_or_top->render(fb, left_pt, Rect{Point{left_wd, bounds.height()}});
         right_or_bottom->render(fb, right_pt, Rect{Point{right_wd, bounds.height()}});
         for (int y = 0; y < bounds.height(); y++) {
            fb.at(origin + Point{left_wd, y}).codepoint = 0x02502;
         }
      } break;
      case Type::TopBottom: {
         const int top_ht = (bounds.height() - 1) * ratio / 100;
         const auto top_pt = origin;
         const int bottom_ht = bounds.height() - 1 - top_ht;
         const auto bottom_pt = origin + Point{0, top_ht + 1};
         left_or_top->render(fb, top_pt, Rect{Point{bounds.width(), top_ht}});
         right_or_bottom->render(fb, bottom_pt, Rect{Point{bounds.width(), bottom_ht}});
         for (int x = 0; x < bounds.width(); x++) {
            fb.at(origin + Point{x, top_ht}).codepoint = 0x02500;
         }
      } break;
      default:
         break;
   }
}

void PanelSplitNode::split(Panel* who, bool vertical) {
   if (who == left_or_top.get()) {
      auto _ = left_or_top.release();
      auto r = std::make_unique<PanelSplitNode>( //
            this, std::unique_ptr<Panel>(who), nullptr, vertical);
      who->parent_ = r.get();
      r->right_or_bottom = std::make_unique<Panel>(Tmux::inst(), r.get());
      left_or_top = std::move(r);
   } else if (who == right_or_bottom.get()) {
      auto _ = right_or_bottom.release();
      auto l = std::make_unique<PanelSplitNode>( //
            this, std::unique_ptr<Panel>(who), nullptr, vertical);
      who->parent_ = l.get();
      l->right_or_bottom = std::make_unique<Panel>(Tmux::inst(), l.get());
      right_or_bottom = std::move(l);
   }
}

//===----------------------------------------------------------------------===//
// Panel class
//===----------------------------------------------------------------------===//

Panel::Panel(Tmux& tmux, PanelSplitNode* parent)
      : PanelNode{parent, PanelNode::Type::Leaf},
        win_{},
        is_scrolling_{false},
        scroll_bounds_{{}},
        global_pos_{},
        id_{global_id++} {
   auto& ptmx = user::services::who_is("/dev/ptmx");
   auto pts = ptmx.invoke<rpc_wrapper::pts::Open>();
   pts_ = pts;
   tmux.on_new_panel(this, pts);
}

Panel* Panel::get_panel(Dir dir) {
   // First, find the parent that matches the dir:
   const bool is_left = dir == Dir::Left;
   const bool is_right = dir == Dir::Right;
   const bool is_up = dir == Dir::Up;
   const bool is_down = dir == Dir::Down;
   const bool is_horizontal = is_left || is_right;
   const bool is_vertical = is_up || is_down;
   // Start from the current leaf node and traverse up
   PanelNode* current = this;
   // First, go up the tree until we find a split that matches our direction
   while (current->parent()) {
      PanelSplitNode* p = current->parent();
      // If we're moving horizontally and found a horizontal split
      // OR if we're moving vertically and found a vertical split
      const bool is_horizontal_split = (p->type() == Type::LeftRight);
      const bool is_vertical_split = (p->type() == Type::TopBottom);
      if ((is_horizontal && is_horizontal_split) || (is_vertical && is_vertical_split)) {
         // Check if we can move in the desired direction
         bool can_move = (is_horizontal && ((is_left && p->right() == current) ||
                                            (is_right && p->left() == current))) ||
                         (is_vertical &&
                          ((is_up && p->bottom() == current) || (is_down && p->top() == current)));
         // If we can, then grab the child node
         if (can_move) {
            // We found a split where we can move in our desired direction
            PanelNode* target = (p->left() == current) ? p->right() : p->left();
            // Find the leaf node in the appropriate direction
            return find_leaf_in_direction(target, dir);
         }
      }
      // Continue up the tree
      current = p;
   }
   return this;
}

Panel* Panel::find_leaf_in_direction(PanelNode* node, Dir dir) {
   if (node == nullptr) return this;
   if (node->type() == Type::Leaf) return dynamic_cast<Panel*>(node);
   auto n = dynamic_cast<PanelSplitNode*>(node);
   // First, find the parent that matches the dir:
   const bool is_left = dir == Dir::Left;
   const bool is_right = dir == Dir::Right;
   const bool is_up = dir == Dir::Up;
   const bool is_down = dir == Dir::Down;
   // For horizontal navigation in a horizontal split
   if (is_left && node->type() == Type::LeftRight) {
      // Go to the rightmost leaf of the left subtree
      return find_leaf_in_direction(n->left(), dir);
   }
   if (is_right && node->type() == Type::LeftRight) {
      // Go to the leftmost leaf of the right subtree
      return find_leaf_in_direction(n->right(), dir);
   }
   // For vertical navigation in a vertical split
   if (is_up && node->type() == Type::TopBottom) {
      // Go to the bottommost leaf of the top subtree
      return find_leaf_in_direction(n->left(), dir);
   }
   if (is_down && node->type() == Type::TopBottom) {
      // Go to the topmost leaf of the bottom subtree
      return find_leaf_in_direction(n->right(), dir);
   }
   // If the split type doesn't match our direction,
   // choose the child that's most in our desired direction
   if (is_left || is_right) {
      auto* result = find_leaf_in_direction(n->left(), dir);
      if (result == nullptr) {
         result = find_leaf_in_direction(n->right(), dir);
      }
      return result;
   } else { // RIGHT or DOWN
      auto* result = find_leaf_in_direction(n->right(), dir);
      if (result == nullptr) {
         result = find_leaf_in_direction(n->left(), dir);
      }
      return result;
   }
}

void Panel::on_raw_char(char c) {
   auto [x, y] = win_.cursor();
   if (vt100_.feed(*this, c) || utf8_.feed(*this, c)) {
      // Do nothing, event emission is handled here
   } else if (c == '\r') {
      win_.move_cursor({0, y});
   } else if (c == '\n') {
      win_.move_cursor({x, y + 1});
   } else if (c == '\b') {
      win_.move_cursor({x - 1, y});
   } else if (std::isprint(c)) {
      win_.at().codepoint = (int)c;
      win_.move_cursor({x + 1, y});
   }
}

void Panel::on_scroll_start() {
   is_scrolling_ = true;
   scroll_bounds_ = win_.bounds();
}

void Panel::on_scroll(Point delta) {
   if (!is_scrolling_) return;
   const auto win_maxp = win_.bounds().max();
   const auto width = win_.bounds().width();
   const auto height = win_.bounds().height();
   // Scrolled past the window boundary, snap to window
   if ((scroll_bounds_.max() + delta).y > win_maxp.y) {
      scroll_bounds_ = win_.bounds();
      return;
   }
   // Snap the min position to the frame
   auto minp = scroll_bounds_.min() + delta;
   minp.y = std::max(0, minp.y);
   minp.x = std::clamp(minp.x, 0, MaxWidth - width);
   // Otherwise, update as normal
   scroll_bounds_ = Rect{minp, minp + Point{width, height}};
}

void Panel::on_scroll_end() { is_scrolling_ = false; }

void Panel::render(jinxes::FrameBuffer& fb, Point origin, Rect bounds) {
   global_pos_ = origin;
   if (is_scrolling_) {
      fb.composite(win_.fb(), origin, scroll_bounds_);
   } else {
      win_.render(fb, origin, bounds);
   }
}

//===----------------------------------------------------------------------===//
// Panel::Window class
//===----------------------------------------------------------------------===//

void Panel::Window::move_cursor(Point where) {
   cursor_.x = where.x;
   cursor_.y = where.y;
   // Adjust the window position if the cursor goes out of it
   const int dy_max = cursor_.y - bounds_.max().y + 1;
   const int dy_min = bounds_.min().y - cursor_.y;
   if (dy_max > 0) {
      bounds_ = {
            bounds_.min() + Point{0, dy_max},
            bounds_.max() + Point{0, dy_max},
      };
   } else if (dy_min > 0) {
      bounds_ = {
            bounds_.min() - Point{0, dy_min},
            bounds_.max() - Point{0, dy_min},
      };
   }
}

void Panel::Window::clear(jinxes::Rect r) {
   for (int x = 0; x < r.width(); x++) {
      for (int y = 0; y < r.height(); y++) {
         fb_.at(r.min() + Point{x, y}).codepoint = 0;
      }
   }
}

void Panel::Window::render(jinxes::FrameBuffer& tgt, Point o, jinxes::Rect b) {
   // Update the window bounds with the new bounds
   bounds_ = Rect{bounds_.min(), bounds_.min() + Point{b.width(), b.height()}};
   // Composite the section into the screen
   tgt.composite(fb_, o, bounds_);
}

//===----------------------------------------------------------------------===//
// Panel::Utf8ParserState class
//===----------------------------------------------------------------------===//

bool Panel::Utf8ParserState::feed(Panel& panel, char c) {
   if (remaining == 0) {
      remaining = jinxes::utf8_char_length(c);
      // Do not parse 8-bit characters
      if (remaining == 1) {
         remaining = 0;
         return false;
      }
   }
   buf[4 - remaining] = c;
   remaining--;
   if (remaining == 0) {
      done(panel);
   }
   return true;
}

void Panel::Utf8ParserState::done(Panel& panel) {
   auto p = reinterpret_cast<const char*>(&buf);
   auto& win = panel.win_;
   auto [x, y] = win.cursor();
   win.at().codepoint = jinxes::pack_utf8_codepoint(p);
   win.move_cursor({x + 1, y});
}

//===----------------------------------------------------------------------===//
// Panel::Vt100ParserState class
//===----------------------------------------------------------------------===//

bool Panel::Vt100ParserState::feed(Panel& panel, char c) {
   // If we're waiting for an alpha character to terminate, then do that
   if (wait_for_alpha) {
      if (std::isalpha(c)) wait_for_alpha = false;
      return true;
   }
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
      wait_for_alpha = true;
      return true;
   }
   // A single alphabet character terminates the escape sequence always
   if (std::isalpha(c)) {
      buf[pos++] = c;
      munching = false;
      done(panel);
      return true;
   }
   // Otherwise, munch this character and return
   buf[pos++] = c;
   return true;
}

void Panel::Vt100ParserState::done(Panel& panel) {
   auto& win = panel.win_;
   const auto [x, y] = win.cursor();
   // Need at least 3 characters to qualify
   if (pos < 3) return;
   // First two should be ESC[
   if (!(buf[0] == '\033' && buf[1] == '[')) return;
   const char last = buf[pos - 1];
   // Check what kinda escape it is
   switch (last) {
      case 'm': { // Attribute modification

      } break;
      case 'H':
         [[fallthrough]];
      case 'f': { // Move cursor to (...)

      } break;
      case 'J': { // Clear from cursor left/right/line
         char cmd = '\0';
         if (pos == 4) cmd = buf[2];
         switch (cmd) {
            case '1': // From cursor up
               break;
            case '2': // Entire screen
               win.clear();
               win.move_cursor({0, 0});
               break;
            case '0': // From cursor down
               [[fallthrough]];
            default:
               break;
         }
      } break;
      case 'K': { // Clear from cursor up/down/screen
         char cmd = '\0';
         if (pos == 4) cmd = buf[2];
         switch (cmd) {
            case '1': // From cursor left
               win.clear(Rect{{0, y}, {x, y + 1}});
               win.move_cursor({0, y});
               break;
            case '2': // Entire line
               win.clear(Rect{{0, y}, {MaxWidth, y + 1}});
               win.move_cursor({0, y});
               break;
            case '0': // From cursor right
               [[fallthrough]];
            default:
               win.clear(Rect{{x, y}, {MaxWidth, y + 1}});
               break;
         }
      } break;
   }
}
