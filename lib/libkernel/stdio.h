#pragma once
#include <stdarg.h>

namespace libkernel {
   constexpr int COUT = 0;
   constexpr int CERR = 1;
   constexpr int CLOG = 2;
   
   int out(const char* format, ...);
   int err(const char* format, ...);
   int log(const char* format, ...);

   /**
    * Formats a string
    * @param  buf     The buffer to contain the formatted string
    * @param  fmt     The string containing the formats
    * @param  args    The arguments for the formats
    * @return         The number of characters written
    */
   int vsprintf(char* buf, const char* fmt, va_list args);

   /**
    * Formats a string
    * @param  buf     The buffer to contain the formatted string
    * @param  fmt     The string containing the formats
    * @param  ...     The arguments for the formats
    * @return         The number of characters written
    */
   int sprintf(char* buf, const char* fmt, ...);

}; // namespace libkernel
