// IWYU pragma: private
#pragma once

#include <cxx/utility.h>
#include <stdint.h>

namespace user::internal {
   template <uint64_t ID>
   inline uint64_t svc0() {
      volatile register uint64_t x0 asm("x0") = 0;
      asm volatile("svc %1" : "+r"(x0) : "i"(ID), "r"(x0));
      return x0;
   }

   template <uint64_t ID>
   inline uint64_t svc1(uint64_t a0) {
      volatile register uint64_t x0 asm("x0") = a0;
      asm volatile("svc %1" : "+r"(x0) : "i"(ID), "r"(x0));
      return x0;
   }

   template <uint64_t ID>
   inline uint64_t svc2(uint64_t a0, uint64_t a1) {
      volatile register uint64_t x0 asm("x0") = a0;
      volatile register uint64_t x1 asm("x1") = a1;
      asm volatile("svc %1" : "+r"(x0) : "i"(ID), "r"(x0), "r"(x1));
      return x0;
   }

   template <uint64_t ID>
   inline uint64_t svc3(uint64_t a0, uint64_t a1, uint64_t a2) {
      volatile register uint64_t x0 asm("x0") = a0;
      volatile register uint64_t x1 asm("x1") = a1;
      volatile register uint64_t x2 asm("x2") = a2;
      asm volatile("svc %1" : "+r"(x0) : "i"(ID), "r"(x0), "r"(x1), "r"(x2));
      return x0;
   }

   template <uint64_t ID>
   inline uint64_t svc5(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4) {
      volatile register uint64_t x0 asm("x0") = a0;
      volatile register uint64_t x1 asm("x1") = a1;
      volatile register uint64_t x2 asm("x2") = a2;
      volatile register uint64_t x3 asm("x3") = a3;
      volatile register uint64_t x4 asm("x4") = a4;
      asm volatile("svc %1" : "+r"(x0) : "i"(ID), "r"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(x4));
      return x0;
   }
} // namespace user::internal
