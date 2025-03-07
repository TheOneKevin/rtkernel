// IWYU pragma: private, include "cxx/type_traits.h"
#pragma once

// ref: https://github.com/llvm-mirror/libcxx

namespace cxx {

   /*===-------------------------------------------------------------------===*/
   // integral_constant, true_type, false_type, void_t

   template <class T, T v>
   struct integral_constant {
      static constexpr const T value = v;
   };

   typedef integral_constant<bool, true> true_type;
   typedef integral_constant<bool, false> false_type;

   template <typename...>
   using void_t = void;

   /*===-------------------------------------------------------------------===*/
   // is_integral + specializations

   template <class T>
   struct is_integral : public false_type {};
   template <>
   struct is_integral<bool> : public true_type {};
   template <>
   struct is_integral<char> : public true_type {};
   template <>
   struct is_integral<signed char> : public true_type {};
   template <>
   struct is_integral<unsigned char> : public true_type {};
   template <>
   struct is_integral<wchar_t> : public true_type {};
   template <>
   struct is_integral<short> : public true_type {};
   template <>
   struct is_integral<unsigned short> : public true_type {};
   template <>
   struct is_integral<int> : public true_type {};
   template <>
   struct is_integral<unsigned int> : public true_type {};
   template <>
   struct is_integral<long> : public true_type {};
   template <>
   struct is_integral<unsigned long> : public true_type {};
   template <>
   struct is_integral<long long> : public true_type {};
   template <>
   struct is_integral<unsigned long long> : public true_type {};
   template <class T>
   inline constexpr bool is_integral_v = is_integral<T>::value;

} // namespace cxx
