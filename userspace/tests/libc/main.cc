#include <user/rpc.h>

#include <exception>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>
#include <iostream>

using namespace user;

void x() {
   throw std::exception{};
}

void* operator new(std::size_t sz){
   std::printf("Allocating: %lu\r\n", sz);
   return std::malloc(sz);
}

void main() {
   // auto& server = initd_system_start();
   std::vector<int> list_of_ints;
   list_of_ints.push_back(1);
   list_of_ints.push_back(2);
   list_of_ints.push_back(3);
   for(auto x : list_of_ints) {
      user::print("%d\r\n", x);
   }
   try { 
      x();
   } catch(...) {
      user::print("Caught exception\r\n");
   }
   std::printf("We are testing printf capability here\r\n");
   std::printf("Testing heterogeneous lookup:\r\n");
   std::unordered_map<std::string, int> my_map;
   std::printf("Finding xyzw (should not allocate)\r\n");
   my_map.find("xyzw");
   std::printf("Inserting xyzw (will allocate)\r\n");
   my_map["xyzw"] = 10;
   std::printf("Finding xyzw (should not allocate)\r\n");
   auto x = my_map.find("xyzw");
   std::printf("map[xyzw] = %d\r\n", x->second);
   // while (true) server.listen_once();
}
