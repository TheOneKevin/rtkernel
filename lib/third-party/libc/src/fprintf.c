#include <stdio.h>

#include <printf/printf.h>

__attribute__((weak)) void _fprintf_adapter(char c, void* fp) {
   putc(c, fp);
}

int fprintf(FILE* __restrict file, const char* __restrict fmt, ...) {
   va_list args;
   va_start(args, fmt);
   int ret = -1;
   ret = vfctprintf(_fprintf_adapter, file, fmt, args);
   va_end(args);
   return ret;
}

int vfprintf(FILE* __restrict file, const char* __restrict fmt, __isoc_va_list args) {
   return vfctprintf(_fprintf_adapter, file, fmt, args);
}

