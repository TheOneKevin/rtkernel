#pragma once

#include <stddef.h>

#ifndef USERSPACE

/**
 * @brief
 * Wrap the C versions (naked memset/memcpy) as internal in C++
 * We still need to expose the C versions for compiler (plain memset/memcpy)
 * to use, as we're in -ffreestanding
 */
namespace cxx::internal {
   extern "C" void *memset(void *ptr, int ch, size_t len);
   extern "C" void memcpy(void *dest, const void *src, size_t len);
   extern "C" void *memmove(void *dest, const void *src, size_t len);
} // namespace cxx::internal
#else
#include <string.h>
#endif

namespace cxx {
   int strcmp(const char *str1, const char *str2);
   void strcpy(char *dest, const char *src);
   void strncpy(char *dest, const char *src, size_t len);
   void strcat(char *dest, const char *src);
   void strncat(char *dest, const char *src, size_t len);
   char *strtok(char *str, const char *delim);
   int atoi(const char *str);
   char const *strchr(char const *str, char ch);
   long strtol(const char *nptr, char **endptr, int base);
   constexpr bool isdigit(char c) { return c >= '0' && c <= '9'; }
   constexpr bool isalpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
   constexpr bool isupper(char c) { return c >= 'A' && c <= 'Z'; }
   constexpr bool isprint(char c) { return (unsigned)c - 0x20 < 0x5f; }

   constexpr size_t strlen(const char *c) {
      size_t len = 0;
      while (*(c++) != 0) len++;
      return len;
   }

   constexpr int memcmp(const char *a, const char *b, size_t len) {
      for (auto i = 0U; i < len; i++) {
         if ((unsigned char)a[i] < (unsigned char)b[i]) {
            return 1;
         } else if ((unsigned char)a[i] > (unsigned char)b[i]) {
            return -1;
         }
      }
      return 0;
   }

#ifndef USERSPACE
   static inline void *memset(void *ptr, int ch, size_t len) {
      return internal::memset(ptr, ch, len); // Patch the (private) C versions
   }

   static inline void memcpy(void *dest, const void *src, size_t len) {
      internal::memcpy(dest, src, len); // Patch the (private) C versions
   }

   static inline void *memmove(void *dest, const void *src, size_t len) {
      return internal::memmove(dest, src, len); // Patch the (private) C versions
   }
#else
   static inline void *memset(void *ptr, int ch, size_t len) {
      return ::memset(ptr, ch, len); // Patch the (private) C versions
   }

   static inline void memcpy(void *dest, const void *src, size_t len) {
      ::memcpy(dest, src, len); // Patch the (private) C versions
   }

   static inline void *memmove(void *dest, const void *src, size_t len) {
      return ::memmove(dest, src, len); // Patch the (private) C versions
   }
#endif
} // namespace cxx
