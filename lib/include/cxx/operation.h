#include <cxx/string.h>

namespace cxx {

   /*===----------------------------------------------------------------------===*/
   // equal_to

   template <class T>
   struct equal_to {
      constexpr bool operator()(const T& lhs, const T& rhs) const noexcept { return lhs == rhs; }
   };

   template <>
   struct equal_to<const char*> {
      bool operator()(const char* lhs, const char* rhs) const noexcept {
         return cxx::strcmp(lhs, rhs) == 0;
      }
   };
} // namespace cxx
