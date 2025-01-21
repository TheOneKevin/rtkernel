#pragma once

#include <stddef.h>

namespace cxx {
   int strlen(const char *str);
   int strcmp(const char *str1, const char *str2);
   void strcpy(char *dest, const char *src);
   void strcat(char *dest, const char *src);
   char *strtok(char *str, const char *delim);
   void *memset(void *ptr, int ch, size_t len);
} // namespace cxx
