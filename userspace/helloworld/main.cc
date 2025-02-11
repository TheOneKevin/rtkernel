#include <user/print.h>
#include <mimalloc/mimalloc.h>

struct A {
   int x = 69;
};

void main() {
   user::print("Hello, World!\r\n");
   auto ptr = mi_malloc(64);
   user::print("Allocated pointer at %llX\r\n", ptr);
   auto ptr2 = new A();
   user::print("Allocated struct at %llX\r\n", ptr2);
   user::print("A.x = %d\r\n", ptr2->x);
   delete ptr2;
   mi_free(ptr);
}
