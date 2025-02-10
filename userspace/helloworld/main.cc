#include <user/print.h>
#include <user/thread.h>

extern "C" void *mi_malloc(size_t size) noexcept;

void main() {
   user::print("Hello, World!\r\n");
   auto ptr = mi_malloc(64);
   user::print("Allocated pointer at %llX\r\n", ptr);
}
