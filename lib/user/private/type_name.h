#pragma once

#include <cxx/array.h>
#include <cxx/string.h>
#include <cxx/utility.h>
#include <stddef.h>

namespace user::internal {

   template <size_t... Idxs>
   constexpr auto substring_as_array(cxx::string_view str, cxx::index_sequence<Idxs...>) {
      return cxx::array{str[Idxs]...};
   }

   template <typename T>
   constexpr auto type_name_array() {
      constexpr auto prefix = cxx::string_view{"[T = "};
      constexpr auto suffix = cxx::string_view{"]"};
      constexpr auto function = cxx::string_view{__PRETTY_FUNCTION__};
      constexpr auto start = function.find(prefix) + prefix.size();
      constexpr auto end = function.rfind(suffix);
      static_assert(start < end);
      constexpr auto name = function.substr(start, (end - start));
      return substring_as_array(name, cxx::make_index_sequence<name.size()>{});
   }

   template <typename T>
   struct type_name_holder {
      static inline constexpr auto value = type_name_array<T>();
   };

} // namespace user::internal

template <typename T>
constexpr auto type_name() -> cxx::string_view {
   constexpr auto& value = user::internal::type_name_holder<T>::value;
   return cxx::string_view{value.data(), value.size()};
}
