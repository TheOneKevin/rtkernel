// IWYU pragma: private, include "cxx/utility.h"
#pragma once

#include "cxx/type_traits.h"

// ref: https://stackoverflow.com/questions/7510182/how-does-stdmove-transfer-values-into-rvalues
// ref: https://stackoverflow.com/questions/27501400/the-implementation-of-stdforward

namespace cxx {

   template <typename T>
   constexpr T&& forward(typename remove_reference<T>::type& t) noexcept {
      return static_cast<T&&>(t);
   }

   template <typename T>
   constexpr T&& forward(typename remove_reference<T>::type&& t) noexcept {
      return static_cast<T&&>(t);
   }

   template <typename T>
   constexpr typename remove_reference<T>::type&& move(T&& arg) {
      return static_cast<typename remove_reference<T>::type&&>(arg);
   }

} // namespace cxx
