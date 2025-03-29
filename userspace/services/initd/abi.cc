#include "initd.h"

extern "C" {
void __crt0_init_hook() {
   stdin = nullptr;
   stdout = nullptr;
   stderr = nullptr;
   user::internal::stdio_file_path_ = "/dev/null";
}
void putchar_log_(char c) { putc_varlog(c); }
void _fprintf_adapter(char c, void* fp) { putchar_log_(c); }
}
