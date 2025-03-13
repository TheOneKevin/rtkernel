#pragma once

#pragma once

#include <cxx/sprintf.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Represents a coordinate on screen. Note, these are 1-indexed.
 */
struct Point {
   int row;
   int col;
};

/**
 * @brief All the possible ANSI formatting color types.
 */
enum class AnsiFormatting { RESET, BLINK, BLACK, RED, GREEN, YELLOW, BLUE, MAGENTA, CYAN, WHITE };

/**
 * @brief
 * Acts exactly like a string builder, where you can append actions
 * or substrings. Then, the final buffer is prepared and exposed. Every
 * action is bound-checked, so overflowed characters are not added to the
 * buffer. The buffer is always null-terminated.
 */
class LineBufferBuilder {
private:
   // The internal buffer
   uint8_t* buf_;
   // The size of the buffer
   size_t N;
   // The total number of elements in the array
   size_t bufidx_ = 0;

public:
   LineBufferBuilder(uint8_t* buf, size_t N) : buf_{buf}, N{N} {}

   /**
    * @brief Add length characters from buf to our buffer.
    *
    * @param buf
    * @param length
    */
   void add(char const* const buf, size_t length) {
      for (size_t i = 0; i < length && !full(); i++) buf_[bufidx_++] = buf[i];
   }

   /**
    * @brief Add the entirety of a null-terminated string to the buffer.
    *
    * @param buf
    */
   void add(char const* buf) {
      for (; *buf && !full(); buf++) buf_[bufidx_++] = *buf;
   }

   /**
    * @brief Add a single character to the buffer
    *
    * @param ch
    */
   void add(char ch) {
      if (!full()) buf_[bufidx_++] = ch;
   }

   /**
    * @brief Format print into the buffer at the current location
    */
   void printf(const char* fmt, ...) {
      va_list args;
      va_start(args, fmt);
      int len = cxx::vsprintf((char*)&buf_[bufidx_], fmt, args);
      va_end(args);
      bufidx_ += len;
   }

   /**
    * @brief Issue VT100 command to move the cursor.
    *
    * @param to
    */
   void moveCursor(Point to) {
      add("\033[");
      add((unsigned)to.row);
      add(';');
      add((unsigned)to.col);
      add('H');
   }

   /**
    * @brief Issue VT100 command to clear the line starting from the cursor.
    */
   void clearLine() { add("\033[K"); }

   /**
    * @brief Issue VT100 commmand to set the text color.
    *
    * @param color
    */
   void setTextColor(AnsiFormatting color) {
      switch (color) {
         case AnsiFormatting::RESET:
            add("\033[0m");
            break;
         case AnsiFormatting::BLINK:
            add("\033[5m");
            break;
         case AnsiFormatting::BLACK:
            add("\033[30m");
            break;
         case AnsiFormatting::RED:
            add("\033[31m");
            break;
         case AnsiFormatting::GREEN:
            add("\033[32m");
            break;
         case AnsiFormatting::YELLOW:
            add("\033[33m");
            break;
         case AnsiFormatting::BLUE:
            add("\033[34m");
            break;
         case AnsiFormatting::MAGENTA:
            add("\033[35m");
            break;
         case AnsiFormatting::CYAN:
            add("\033[36m");
            break;
         case AnsiFormatting::WHITE:
            add("\033[37m");
            break;
      }
   }

   /**
    * @brief Adds a number, converted to a string of the given base.
    * Note, we do not add prefices like 0x or 0b.
    *
    * @param num
    * @param base
    */
   void add(uint32_t num, unsigned int base = 10) {
      size_t n = 0;
      uint32_t d = 1;
      while ((num / d) >= base) d *= base;
      while (d != 0 && !full()) {
         uint32_t dgt = num / d;
         num %= d;
         d /= base;
         if (n || dgt > 0 || d == 0) {
            buf_[bufidx_++] = dgt + (dgt < 10 ? '0' : 'a' - 10);
            ++n;
         }
      }
   }

   void add_binary(uint8_t num) {
      for (int i = 7; i >= 0; i--) {
         int k = num >> i;
         if (k & 1)
            add('1');
         else
            add('0');
      }
   }

   // Grab the number of characters in the buffer.
   size_t size() const { return bufidx_; }

   // Checks if the buffer is full.
   bool full() const { return bufidx_ == N; }

   // Finalizes the buffer with null pointer
   void finalize() { buf_[bufidx_] = 0; }

   // Reset the buffer
   void reset() { bufidx_ = 0; }
};
