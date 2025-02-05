#include <stdarg.h>

namespace cxx {
   /**
    * Formats a string
    * @param  buf     The buffer to contain the formatted string
    * @param  fmt     The string containing the formats
    * @param  ...     The arguments for the formats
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
} // namespace cxx
