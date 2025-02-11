#include <cxx/type_traits.h>
#include <mimalloc/mimalloc.h>
#include <user/print.h>
#include <user/rpc.h>

#include "cxx/string.h"

struct A {
   int x = 69;
   int member(int x) {
      this->x = x;
      return x + 1;
   }
};

int my_rpc_function(int x, int y) { return x + y; }

static void print_string_view(cxx::string_view str) {
   // FIXME(kevin): We should figure out how to print string_view
   char* c_str = new char[str.size() + 1];
   cxx::memcpy(c_str, str.data(), str.size());
   c_str[str.size()] = 0;
   user::print("%s", c_str);
   delete[] c_str;
}

void main() {
   user::print("Hello, World!\r\n");
   auto ptr = mi_malloc(64);
   user::print("Allocated pointer at %llX\r\n", ptr);
   auto ptr2 = new A();
   user::print("Allocated struct at %llX\r\n", ptr2);
   user::print("A.x = %d\r\n", ptr2->x);
   delete ptr2;
   mi_free(ptr);

   user::rpc::client client{0};
   auto name = client.invoke<my_rpc_function>(10, 20);
   user::print("Invoking: ");
   print_string_view(name);
   user::print("\r\n");

   user::rpc::server server{};
   server.add_handler<my_rpc_function>();
}
