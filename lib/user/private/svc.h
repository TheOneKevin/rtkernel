#pragma once

#include <cxx/util.h>
#include <stdint.h>

#include "cxx/__internal/tuple.h"

namespace user::internal {
   template <uint64_t ID, typename... Args>
      requires(sizeof...(Args) <= 5)
   inline uint64_t svc(Args... args) {
      volatile register uint64_t x0 asm("x0") = 0;
      volatile register uint64_t x1 asm("x1") = 0;
      volatile register uint64_t x2 asm("x2") = 0;
      volatile register uint64_t x3 asm("x3") = 0;
      volatile register uint64_t x4 asm("x4") = 0;
      constexpr auto arity = sizeof...(Args);
      auto arg_tuple = cxx::make_tuple(args...);
      if constexpr (arity > 0) x0 = cxx::get<0>(arg_tuple);
      if constexpr (arity > 1) x1 = cxx::get<1>(arg_tuple);
      if constexpr (arity > 2) x2 = cxx::get<2>(arg_tuple);
      if constexpr (arity > 3) x3 = cxx::get<3>(arg_tuple);
      if constexpr (arity > 4) x4 = cxx::get<4>(arg_tuple);
      asm volatile("svc %1" : "+r"(x0) : "i"(ID), "r"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(x4));
      return x0;
   }
} // namespace user::internal
