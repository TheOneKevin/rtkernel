#include <cxx/hash_map.h>
#include <cxx/string.h>
#include <cxx/type_traits.h>
#include <cxx/utility.h>
#include <mimalloc/mimalloc.h>
#include <user/print.h>
#include <user/rpc.h>
#include <user/syscalls.h>
#include <user/thread.h>

#include "interface.h"

struct A {
   int x = 69;
   int member(int x) {
      this->x = x;
      return x + 1;
   }
};

void main() {
   // Test mimalloc
   user::print("Hello, World!\r\n");
   auto ptr = mi_malloc(64);
   user::print("Allocated pointer at %llX\r\n", ptr);
   auto ptr2 = new A();
   user::print("Allocated struct at %llX\r\n", ptr2);
   user::print("A.x = %d\r\n", ptr2->x);
   delete ptr2;
   mi_free(ptr);

   // Test hash map insertion deletion etc...
   cxx::HashMap<const char*, int, 32> map;
   map.insert("hello", 1);
   map.insert("world", 2);
   map.insert("foo", 3);
   user::print("map[\"hello\"] = %d\r\n", map.find("hello")->value);
   user::print("map[\"world\"] = %d\r\n", map.find("world")->value);
   user::print("map[\"foo\"] = %d\r\n", map.find("foo")->value);

   map.insert("hello", 4);
   user::print("map[\"hello\"] = %d\r\n", map.find("hello")->value);

   map.remove("foo");
   if (map.find("foo") == nullptr) {
      user::print("map[\"foo\"] was removed\r\n");
   } else {
      user::print("Error: map[\"foo\"] was not removed\r\n");
   }

   // Test cxx::tuple and cxx::array
   auto tup = cxx::make_tuple(10, 20, 30);
   user::print("Tuple = {%d, %d, %d}\r\n", cxx::get<0>(tup), cxx::get<1>(tup), cxx::get<2>(tup));

   // Start the server thread
   auto server_tid = user::thread::create(0, "bin/helloserver.elf");
   assert(server_tid > 0);

   // Test IPC call to server
   auto result = user::rpc::client{server_tid}.invoke<my_rpc_function>(10, 20);
   user::print("Result = %d\r\n", result);

   // Start the idle thread
   int idle_tid = user::thread::create(3, "bin/helloidle.elf");
   assert(idle_tid > 0);
   user::rpc::client{idle_tid}.invoke<idle_task_ready>();

   // while (true) {
   //    uint64_t syscall_time = user::syscalls::AwaitEvent((int)user::syscalls::Event::UPDATE_TIME);
   //    uint64_t read_time = platform::PeripheralMemoryMap.SysTimer.CLO.val();
   //    user::print("Syscall time: %llu, Read time: %llu, Diff: %llu\r\n", syscall_time, read_time,
   //                read_time - syscall_time);
   // }

   uint64_t max = 0;
   while (true) {
      uint64_t before_time = platform::PeripheralMemoryMap.SysTimer.CLO.val();
      uint64_t await_time = user::syscalls::AwaitEvent((int)user::syscalls::Event::UPDATE_TIME);
      uint64_t diff = await_time - before_time;

      if (diff > max) {
         max = diff;
         user::print("Max diff: %llu\r", max / 1_ms);
      }
   }
}
