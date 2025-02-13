#include "cxx/string.h"

using namespace cxx;

int cxx::strlen(const char *str) {
   int len = 0;
   while (*str) {
      len++;
      str++;
   }

   return len;
}

int cxx::strcmp(const char *str1, const char *str2) {
   while (*str1 && *str2) {
      if (*str1 != *str2) {
         return *str1 - *str2;
      }
      str1++;
      str2++;
   }

   return *str1 - *str2;
}

void cxx::strcpy(char *dest, const char *src) {
   while (*src) {
      *dest = *src;
      dest++;
      src++;
   }
   *dest = '\0';
}

void cxx::strncpy(char *dest, const char *src, size_t len) {
   while (*src && len) {
      *dest = *src;
      dest++;
      src++;
      len--;
   }
   *dest = '\0';
}

void cxx::strcat(char *dest, const char *src) {
   while (*dest) {
      dest++;
   }
   while (*src) {
      *dest = *src;
      dest++;
      src++;
   }
   *dest = '\0';
}

void cxx::strncat(char *dest, const char *src, size_t len) {
   while (*dest) {
      dest++;
   }
   while (*src && len) {
      *dest = *src;
      dest++;
      src++;
      len--;
   }
   *dest = '\0';
}

char *cxx::strtok(char *str, const char *delim) {
   static char *last = NULL;

   if (str) {
      last = str;
   } else {
      if (!last) {
         return NULL;
      }
      str = last;
   }

   // jump over the leading delims
   while (*str) {
      const char *d = delim;
      int is_delim = 0;
      while (*d) {
         if (*str == *d) {
            is_delim = 1;
            break;
         }
         d++;
      }
      if (!is_delim) {
         break;
      }
      str++;
   }
   if (!*str) {
      last = NULL;
      return NULL;
   }

   char *token_start = str;

   while (*str) {
      const char *d = delim;
      while (*d) {
         if (*str == *d) {
            *str = '\0';
            last = str + 1;
            return token_start;
         }
         d++;
      }
      str++;
   }

   last = NULL;
   return token_start;
}

// The compiler needs memset and memcpy

extern "C" void *memset(void *ptr, int ch, size_t len) {
   char *p = (char *)ptr;
   while (len--) {
      *p = ch;
      p++;
   }

   return ptr;
}

extern "C" void memcpy(void *dest, const void *src, size_t len) {
   char *d = (char *)dest;
   const char *s = (const char *)src;
   while (len--) {
      *d = *s;
      d++;
      s++;
   }
}

extern "C" void *memmove(void *dest, const void *src, size_t len) {
   char *d = (char *)dest;
   const char *s = (const char *)src;
   if (d < s) {
      while (len--) {
         *d = *s;
         d++;
         s++;
      }
   } else {
      d += len;
      s += len;
      while (len--) {
         d--;
         s--;
         *d = *s;
      }
   }

   return dest;
}

int cxx::atoi(const char *str) {
   int result = 0;
   int sign = 1;
   bool started = false;
   // Skip leading whitespace
   while (*str == ' ' || *str == '\t' || *str == '\n' || *str == '\r') {
      str++;
   }
   // Handle sign
   if (*str == '-') {
      sign = -1;
      str++;
   } else if (*str == '+') {
      str++;
   }
   // Process digits
   while (*str >= '0' && *str <= '9') {
      started = true;
      result = result * 10 + (*str - '0');
      str++;
   }
   return started ? sign * result : 0;
}

char const *cxx::strchr(const char *str, char ch) {
   // Search until we find the character or hit the null terminator
   while (*str != '\0') {
      if (*str == ch) return str;
      str++;
   }
   // Handle case where we're searching for null terminator
   if (ch == '\0') return (char *)str;
   // Character not found
   return nullptr;
}
