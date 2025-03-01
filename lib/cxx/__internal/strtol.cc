#include "cxx/__internal/cstring.h"

#define EINVAL 22
#define ERANGE 24
#ifndef ULONG_MAX
#define ULONG_MAX ((unsigned long)(~0L)) /* 0xFFFFFFFF */
#endif

#ifndef LONG_MAX
#define LONG_MAX ((long)(ULONG_MAX >> 1)) /* 0x7FFFFFFF */
#endif

#ifndef LONG_MIN
#define LONG_MIN ((long)(~LONG_MAX)) /* 0x80000000 */
#endif

static bool is_valid_digit(char c, int base) {
   if (base <= 10) {
      return c >= '0' && c < '0' + base;
   } else {
      return (c >= '0' && c <= '9') || (c >= 'A' && c < 'A' + base - 10) ||
             (c >= 'a' && c < 'a' + base - 10);
   }
}

static int char_to_value(char c) {
   if (c >= '0' && c <= '9') {
      return c - '0';
   } else if (c >= 'A' && c <= 'Z') {
      return c - 'A' + 10;
   } else if (c >= 'a' && c <= 'z') {
      return c - 'a' + 10;
   }
   return 0;
}

extern int errno;

long cxx::strtol(const char *nptr, char **endptr, int base) {
   // Skip leading whitespace
   while (*nptr == ' ' || *nptr == '\t' || *nptr == '\n' || *nptr == '\v' || *nptr == '\f' ||
          *nptr == '\r') {
      nptr++;
   }

   // Handle sign
   bool negative = false;
   if (*nptr == '-') {
      negative = true;
      nptr++;
   } else if (*nptr == '+') {
      nptr++;
   }

   // Determine base if not specified
   if (base == 0) {
      if (*nptr == '0') {
         nptr++;
         if (*nptr == 'x' || *nptr == 'X') {
            base = 16;
            nptr++;
         } else {
            base = 8;
            // Go back one character since we've already consumed the '0'
            nptr--;
         }
      } else {
         base = 10;
      }
   } else if (base == 16) {
      // Optional "0x" or "0X" prefix for hex
      if (*nptr == '0' && (*(nptr + 1) == 'x' || *(nptr + 1) == 'X')) {
         nptr += 2;
      }
   }

   // Validate base
   if (base < 2 || base > 36) {
      errno = EINVAL;
      if (endptr) {
         *endptr = (char *)nptr;
      }
      return 0;
   }

   // Convert string to long
   long result = 0;
   bool overflow = false;
   const char *start = nptr;

   while (is_valid_digit(*nptr, base)) {
      // Check for overflow
      if (result > LONG_MAX / base ||
          (result == LONG_MAX / base && char_to_value(*nptr) > LONG_MAX % base + negative)) {
         overflow = true;
         break;
      }

      result = result * base + char_to_value(*nptr);
      nptr++;
   }

   // Set endptr to the character that stopped the scan
   if (endptr) {
      // If no conversion was performed, point to the original string
      if (nptr == start) {
         *endptr = (char *)start;
      } else {
         *endptr = (char *)nptr;
      }
   }

   // Handle overflow
   if (overflow) {
      errno = ERANGE;
      return negative ? LONG_MIN : LONG_MAX;
   }

   // Apply sign
   return negative ? -result : result;
}
