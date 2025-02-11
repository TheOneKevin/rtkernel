#pragma once

#include <stddef.h>

namespace cxx {

   // FIXME(kevin): Move to string.h one day
   constexpr size_t __cx_strlen(const char* c) {
      size_t len = 0;
      while (*(c++) != 0) len++;
      return len;
   }

   constexpr bool __cx_memcmp(const char* a, const char* b, size_t len) {
      for (auto i = 0U; i < len; i++) {
         if (a[i] != b[i]) return false;
      }
      return true;
   }

   class string_view {
   private:
      const char* const data_;
      const size_t len_;

   public:
      constexpr string_view(const char* str) : data_(str), len_(__cx_strlen(str)) {}
      constexpr string_view(const char* str, size_t len) : data_(str), len_(len) {}
      constexpr size_t size() const { return len_; }
      constexpr size_t length() const { return len_; }
      constexpr string_view substr(size_t pos, size_t len = -1) const {
         if (pos > len_) return string_view(""); // Out of range
         len = (pos + len > len_) ? len_ - pos : len;
         return string_view(data_ + pos, len);
      }
      constexpr size_t rfind(string_view sub) const {
         for (size_t i = len_; i-- > 0;) {
            if (i + sub.size() <= len_ && __cx_memcmp(data_ + i, sub.data_, sub.size())) {
               return i;
            }
         }
         return -1;
      }
      constexpr size_t find(string_view sub) const {
         for (size_t i = 0; i + sub.size() <= len_; ++i) {
            if (__cx_memcmp(data_ + i, sub.data_, sub.size())) {
               return i;
            }
         }
         return -1;
      }
      constexpr char operator[](size_t index) const {
         if (index >= len_) return 0;
         return data_[index];
      }
      constexpr const char* data() const { return data_; }
   };

} // namespace cxx
