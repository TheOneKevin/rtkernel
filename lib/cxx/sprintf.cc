#include <cxx/printf_impl.h>
#include <cxx/sprintf.h>

static void swrite_sbuf__(char c, char** buf) {
   **buf = c;
   *buf += 1;
}

int cxx::sprintf(char* buf, const char* fmt, ...) {
   va_list args;
   va_start(args, fmt);
   int ret = vsprintf(buf, fmt, args);
   va_end(args);
   return ret;
}

int cxx::vsprintf(char* buf, const char* fmt, va_list args) {
   char* modbuf = buf;
   int ret = cxx::vssprintf<swrite_sbuf__>(modbuf, fmt, args);
   return ret;
}
