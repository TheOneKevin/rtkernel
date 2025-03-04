#pragma once

#include <stddef.h>

#include <cxx/source_location.h>
#include <cxx/type_traits.h>

#include <cxx/__internal/macros.h>
#include <cxx/__internal/forward_move.h>

// Placement-new operator
void* operator new(size_t, void*) throw();

namespace cxx {
   using nullptr_t = decltype(nullptr);

   template <typename T>
   constexpr T max(T const& a, T const& b) {
      return a < b ? b : a;
   }

   template <typename T>
   constexpr T min(T const& a, T const& b) {
      return a < b ? a : b;
   }

   template <typename T>
   constexpr T align_down(T const& val, T const& align) {
      return val & ~(align - 1);
   }

   template <typename T>
   constexpr T align_up(T const& val, T const& align) {
      return (val + align - 1) & ~(align - 1);
   }

   /**
    * @brief Given a 64-bit number X, returns X[High:Low]. Bit indices are in
    * [0, 63] and High >= Low must be obeyed.
    *
    * @tparam High The high index to select (inclusive).
    * @tparam Low  The low index to select (inclusive).
    */
   template <unsigned High, unsigned Low>
      requires(High <= 63) && (Low <= 63) && (High >= Low)
   constexpr auto bits(uint64_t X) {
      unsigned count = High - Low + 1;
      uint64_t mask = (count == 64) ? ~0ULL : (((1ULL << count) - 1) << Low);
      return (X & mask) >> Low;
   }

   /**
    * @brief Structure to encapsulate a pair of types (T, V). Access
    * via (first, second) or (start, end) or (x, y).
    * 
    * @tparam T First type 
    * @tparam V Second type
    */
   template <typename T, typename V = T>
   struct pair final {
      union {
         T first;
         T start;
         T x;
      };
      union {
         V second;
         V end;
         V y;
      };

      constexpr pair() = default;
      constexpr pair(T x, V y) : x{x}, y{y} {}
   };
} // namespace cxx
