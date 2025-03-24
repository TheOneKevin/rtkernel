#include "framebuffer.h"

#include <cstdio>
#include <stdexcept>

using namespace jinxes;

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

uint32_t jinxes::pack_utf8_codepoint(char const*& str) {
   int char_len = utf8_char_length(*str);
   if (char_len <= 0) {
      str++;         // Handle invalid UTF-8 sequence
      return 0xFFFD; // Unicode replacement character
   }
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
   str += char_len;
   return codepoint;
}

char* jinxes::unpack_utf8_codepoints(uint32_t codepoint, char* buf) {
   if (codepoint <= 0x7F) {
      // Single byte (ASCII)
      *(buf++) = codepoint == 0 ? ' ' : static_cast<char>(codepoint);
   } else if (codepoint <= 0x7FF) {
      // Two bytes
      *(buf++) = static_cast<char>(0xC0 | ((codepoint >> 6) & 0x1F));
      *(buf++) = static_cast<char>(0x80 | (codepoint & 0x3F));
   } else if (codepoint <= 0xFFFF) {
      // Three bytes
      *(buf++) = static_cast<char>(0xE0 | ((codepoint >> 12) & 0x0F));
      *(buf++) = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
      *(buf++) = static_cast<char>(0x80 | (codepoint & 0x3F));
   } else if (codepoint <= 0x10FFFF) {
      // Four bytes
      *(buf++) = static_cast<char>(0xF0 | ((codepoint >> 18) & 0x07));
      *(buf++) = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F));
      *(buf++) = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
      *(buf++) = static_cast<char>(0x80 | (codepoint & 0x3F));
   } else {
      // Invalid codepoint - replace with Unicode replacement character
      *(buf++) = static_cast<char>(0xEF);
      *(buf++) = static_cast<char>(0xBF);
      *(buf++) = static_cast<char>(0xBD);
   }
   return buf;
}

bool Pixel::render_attrs() const {
   bool modified = false;
   if (attrs.invert) {
      std::printf("\033[7m");
      modified = true;
   }
   if (attrs.has_fg) {
      if (attrs.fg_256)
         std::printf("\033[38;5;%dm", attrs.fg);
      else
         std::printf("\033[%dm", attrs.fg);
      modified = true;
   }
   if (attrs.has_bg) {
      if (attrs.bg_256)
         std::printf("\033[48;5;%dm", attrs.bg);
      else
         std::printf("\033[%dm", attrs.bg);
      modified = true;
   }
   if(attrs.bold) {
      std::printf("\033[1m");
      modified = true;
   }
   return modified;
}

FrameBuffer::FrameBuffer(int nrows, int ncols) : Rows{nrows}, Cols{ncols} {
   nrow_ = Rows;
   ncol_ = Cols;
   fb_ = new Pixel[Rows * Cols];
   clear();
}

FrameBuffer::FrameBuffer(const char* data, int nrows, int ncols) : FrameBuffer{nrows, ncols} {
   const char* ptr = data;
   nrow_ = 0;
   ncol_ = 0;
   int col_ = 0;
   while (true) {
      char c = *ptr;
      if (nrow_ >= Rows || col_ >= Cols) {
         break;
      } else if (c == 0) {
         break;
      } else if (c == '\n') {
         nrow_++;
         ncol_ = std::max(ncol_, col_);
         col_ = 0;
         ptr++;
      } else if (c == '\r') {
         ptr++;
      } else {
         uint32_t cp = pack_utf8_codepoint(ptr);
         fb_[nrow_ * Cols + col_++] = Pixel{cp, 0};
      }
   }
}

void FrameBuffer::composite(FrameBuffer& other, int row, int col) {
   auto [M, N] = other.dims();
   for (int i = 0; i < N && i + row < nrow_; i++) {
      for (int j = 0; j < M && j + col < ncol_; j++) {
         Pixel p = other.at(i, j);
         Pixel q = at(i + row, j + col);
         if (p.attrs.is_modifier) {
            q.attrs._ = p.attrs._;
            q.attrs.is_modifier = 0;
         } else {
            q = p;
         }
         at(i + row, j + col) = q;
      }
   }
}

void FrameBuffer::dump() {
   char buf[5];
   for (int i = 0; i < nrow_; i++) {
      for (int j = 0; j < ncol_; j++) {
         // If the FB didn't change with the last FB, then don't render
         // this pixel
         auto cur_pixel = at(i, j);
         bool rendered_attrs = cur_pixel.render_attrs();
         auto st = &buf[0];
         auto fn = unpack_utf8_codepoints(cur_pixel.codepoint, st);
         for (; st != fn; st++) {
            std::fputc(*st, stdout);
         }
         if (rendered_attrs) {
            std::printf("\033[0m");
         }
      }
      std::printf("\r\n");
   }
}

void FrameBuffer::render(FrameBuffer& prev, bool render_dirty) {
   if (dims() != prev.dims()) {
      throw std::invalid_argument{"frame buffer dimensions must be equal!"};
   }
   char buf[5];
   int last_row = -10;
   int last_col = -10;
   bool first_render = true;
   for (int i = 0; i < nrow_; i++) {
      for (int j = 0; j < ncol_; j++) {
         // If the FB didn't change with the last FB, then don't render
         // this pixel
         auto cur_pixel = at(i, j);
         bool is_dirty = cur_pixel != prev.at(i, j);
         if (!is_dirty && !render_dirty) {
            continue;
         }
         // If the cursor position needs explicit update
         if (last_row != i || j - last_col > 1 || first_render) {
            std::printf("\033[%d;%dH", i + 1, j + 1);
         }
         // Render all the attributes, or the dirty sections of the screen
         bool rendered_attrs = true;
         if (!render_dirty) {
            rendered_attrs = cur_pixel.render_attrs();
         } else if (is_dirty && render_dirty) {
            std::printf("\033[45m");
         }
         // Render the UTF8 characters now
         auto st = &buf[0];
         auto fn = unpack_utf8_codepoints(cur_pixel.codepoint, st);
         for (; st != fn; st++) {
            std::fputc(*st, stdout);
         }
         // If we rendered any attributes, reset them now
         if (rendered_attrs) {
            std::printf("\033[0m");
         }
         // Update the last rendered positions
         last_row = i, last_col = j;
         first_render = false;
      }
   }
}
