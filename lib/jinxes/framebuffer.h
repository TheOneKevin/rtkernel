#pragma once

#include <cxx/utility.h>
#include <stdint.h>

#include <algorithm>

namespace jinxes {

   uint32_t pack_utf8_codepoint(char const*& str);
   char* unpack_utf8_codepoints(uint32_t codepoint, char* buf);

   static constexpr int utf8_char_length(unsigned char first_byte) {
      if ((first_byte & 0x80) == 0) {
         // 0xxxxxxx - Single byte ASCII character
         return 1;
      } else if ((first_byte & 0xE0) == 0xC0) {
         // 110xxxxx - Two byte character
         return 2;
      } else if ((first_byte & 0xF0) == 0xE0) {
         // 1110xxxx - Three byte character
         return 3;
      } else if ((first_byte & 0xF8) == 0xF0) {
         // 11110xxx - Four byte character
         return 4;
      } else {
         // Invalid UTF-8 leading byte
         return -1;
      }
   }

   static constexpr uint32_t pack_single_utf8_char(char const* str) {
      int char_len = utf8_char_length(*str);
      if (char_len <= 0) return 0xFFFD; // Unicode replacement character
      uint32_t codepoint = 0;
      switch (char_len) {
         case 1:
            codepoint = *str;
            break;
         case 2:
            codepoint = (*str & 0x1F) << 6;
            codepoint |= (*(str + 1) & 0x3F);
            break;
         case 3:
            codepoint = (*str & 0x0F) << 12;
            codepoint |= (*(str + 1) & 0x3F) << 6;
            codepoint |= (*(str + 2) & 0x3F);
            break;
         case 4:
            codepoint = (*str & 0x07) << 18;
            codepoint |= (*(str + 1) & 0x3F) << 12;
            codepoint |= (*(str + 2) & 0x3F) << 6;
            codepoint |= (*(str + 3) & 0x3F);
            break;
      }
      return codepoint;
   }

   union PixelAttrs {
      struct PACKED {
         /// @brief ANSI background color
         uint32_t bg : 8;
         /// @brief Set to make the BG color effective
         uint32_t has_bg : 1;
         /// @brief Set if `bg` is 256-color
         uint32_t bg_256 : 1;
         /// @brief ANSI foreground color
         uint32_t fg : 8;
         /// @brief Set to make the FG color effective
         uint32_t has_fg : 1;
         /// @brief Set if `fg` is 256-color
         uint32_t fg_256 : 1;
         /// @brief Set to to invert the color at the pixel
         uint32_t invert : 1;
         /// @brief Set to only apply attributes, and ignore codepoint
         uint32_t is_modifier : 1;
         /// @brief Set to make text bold
         uint32_t bold : 1;
         /// @brief Extra bits here
         uint32_t reserved : 9;
      };
      uint32_t _ = 0;
   };

   struct PACKED Pixel final {
      uint32_t codepoint = 0;
      PixelAttrs attrs{};

      static Pixel from_utf8(const char* buf) {
         Pixel result{};
         result.codepoint = pack_utf8_codepoint(buf);
         return result;
      }
      bool operator==(Pixel const& other) const {
         return other.codepoint == codepoint && other.attrs._ == attrs._;
      }
      bool operator!=(Pixel const& other) const { return !(*this == other); }
      bool render_attrs() const;
   };
   static_assert(sizeof(Pixel) == 8);

   struct Point {
      int x;
      int y;

   public:
      constexpr bool in_bounds(Point other) {
         return x >= 0 && x < other.x && y >= 0 && y < other.y;
      }
      bool operator==(Point const& other) const { return other.x == x && other.y == y; }
      bool operator!=(Point const& other) const { return !(*this == other); }
      Point operator+(Point const& other) const { return Point{x + other.x, y + other.y}; }
      Point operator-(Point const& other) const { return Point{x - other.x, y - other.y}; }
   };

   struct Rect {
   public:
      constexpr Rect(Point A) : A{0, 0}, B{A} {}
      constexpr Rect(Point A, Point B) : A{A}, B{B} {}
      constexpr Point min() const { return Point{std::min(A.x, B.x), std::min(A.y, B.y)}; }
      constexpr Point max() const { return Point{std::max(A.x, B.x), std::max(A.y, B.y)}; }
      constexpr int width() const { return max().x - min().x; }
      constexpr int height() const { return max().y - min().y; }

   private:
      Point A, B;
   };

   struct FrameBuffer final {
   public:
      FrameBuffer(int nrows, int ncols);
      FrameBuffer(const char* data, int nrows, int ncols);
      auto& at(int row, int col) {
         row = std::clamp(row, 0, nrow_), col = std::clamp(col, 0, ncol_);
         return fb_[row * Cols + col];
      }
      auto const& at(int row, int col) const {
         row = std::clamp(row, 0, nrow_), col = std::clamp(col, 0, ncol_);
         return fb_[row * Cols + col];
      }
      auto& at(Point p) { return at(p.y, p.x); }
      auto const& at(Point p) const { return at(p.y, p.x); }
      Point dims() const { return {ncol_, nrow_}; }
      void clear() { std::memset(fb_, 0, Rows * Cols * sizeof(Pixel)); }

      /**
       * @brief Composite a rectangular section `source` from the given
       * framebuffer `fb` onto ourself at point `target`.
       */
      void composite(FrameBuffer const& fb, Point target, Rect source);

      /**
       * @brief Composite the entire framebuffer `other` into ourself
       * at the point given by `row` and `col`.
       */
      void composite(FrameBuffer const& other, int row, int col) {
         composite(other, Point{col, row});
      }

      /**
       * @brief Composite the entire framebuffer `other` into ourself at `p`
       */
      void composite(FrameBuffer const& other, Point p) { //
         composite(other, p, Rect{other.dims()});
      }

      /**
       * @brief Render ourself given the previous framebuffer `prev`. Will only
       * render the dirty sections when comparing to `prev`. When `render_dirty`
       * is set to true, the dirty sections are highlighted in magenta.
       */
      void render(FrameBuffer& prev, bool render_dirty = false);

      /**
       * @brief Will dump the entire contents of this framebuffer into stdout.
       */
      void dump();

   private:
      const int Rows;
      const int Cols;
      Pixel* fb_;
      int nrow_;
      int ncol_;
   };

} // namespace jinxes
