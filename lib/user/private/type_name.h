// IWYU pragma: private
#pragma once

#include <string_view>
#include <array>

namespace user::internal {

   template <size_t... Idxs>
   constexpr auto substring_as_array(std::string_view str, std::index_sequence<Idxs...>) {
      return std::array<char, sizeof...(Idxs)>{str[Idxs]...};
   }

   template <typename T>
   constexpr auto type_name_array() {
      constexpr auto prefix = std::string_view{"[T = "};
      constexpr auto suffix = std::string_view{"]"};
      constexpr auto function = std::string_view{__PRETTY_FUNCTION__};
      constexpr auto start = function.find(prefix) + prefix.size();
      constexpr auto end = function.rfind(suffix);
      static_assert(start < end);
      constexpr auto name = function.substr(start, (end - start));
      return substring_as_array(name, std::make_index_sequence<name.size()>{});
   }

   template <typename T>
   struct type_name_holder {
      static inline constexpr auto value = type_name_array<T>();
   };

} // namespace user::internal

template <typename T>
constexpr auto type_name() -> std::string_view {
   constexpr auto& value = user::internal::type_name_holder<T>::value;
   return std::string_view{value.data(), value.size()};
}
