#pragma once

#include <stddef.h>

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

namespace cxx {
   int strlen(const char *str);
   int strcmp(const char *str1, const char *str2);
   void strcpy(char *dest, const char *src);
   void strncpy(char *dest, const char *src, size_t len);
   void strcat(char *dest, const char *src);
   void strncat(char *dest, const char *src, size_t len);
   char *strtok(char *str, const char *delim);
   bool str_startswith(const char *str, const char *prefix);

   int atoi(const char *str);
   void uitoa(unsigned int num, unsigned int base, char *buf);
   void itoa(int num, char *buf);

   static inline void *memset(void *ptr, int ch, size_t len) {
      return internal::memset(ptr, ch, len); // Patch the (private) C versions
   }

   static inline void memcpy(void *dest, const void *src, size_t len) {
      internal::memcpy(dest, src, len); // Patch the (private) C versions
   }

   static inline void *memmove(void *dest, const void *src, size_t len) {
      return internal::memmove(dest, src, len); // Patch the (private) C versions
   }

   constexpr int isspace(int ch) { return ch == ' ' || (unsigned)ch - '\t' < 5; }
   constexpr int isdigit(int ch) { return (unsigned)ch - '0' < 10; }
} // namespace cxx
