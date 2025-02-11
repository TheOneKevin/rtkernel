#pragma once

#include <cxx/type_traits.h>

namespace cxx {

   template <class T, class U>
   concept __same_as_impl = cxx::is_same<T, U>::value;

   template <class T, class U>
   concept same_as = __same_as_impl<T, U> && __same_as_impl<U, T>;

   template <typename T>
   concept integral = is_integral<T>::value;

   template <typename T>
   concept pointer = is_pointer<T>::value;

   template <typename T>
   concept c_str = (same_as<T, char *> || same_as<T, const char *>);

   template <typename From, typename To>
   concept convertible_to = requires(From f) {
      { static_cast<To>(f) } -> same_as<To>;
   };

   template <typename T>
   concept equality_comparable = requires(const T &a, const T &b) {
      { a == b } -> convertible_to<bool>;
   };

   template <typename Alloc>
   concept valid_allocator =
         requires(Alloc alloc, typename Alloc::value_type *ptr, Alloc::size_type n) {
            typename Alloc::value_type;
            typename Alloc::pointer;
            typename Alloc::size_type;

            { alloc.allocate(n) } -> same_as<typename Alloc::pointer>;
            { alloc.deallocate(ptr, n) } -> same_as<void>;
         };

} // namespace cxx
