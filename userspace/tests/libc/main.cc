#include <user/rpc.h>

#include "services/interface.h"
#include <exception>
#include <system_error>
#include <cstdio>
#include <vector>

using namespace user;

void x() {
   throw std::exception{};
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
   // while (true) server.listen_once();
}
