#pragma once

#include <cxx/type_traits.h>

namespace cxx {

   template <class T, class U>
   concept __same_as_impl = cxx::is_same<T, U>::value;

   template <class T, class U>
   concept same_as = __same_as_impl<T, U> && __same_as_impl<U, T>;

} // namespace cxx
