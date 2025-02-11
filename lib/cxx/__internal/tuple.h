#pragma once

// ref: Claude AI

#include <cxx/__internal/forward_move.h>
#include <cxx/type_traits.h>
#include <stddef.h>

namespace cxx {
   // Forward declarations
   template <typename... Types>
   class tuple;

   template <size_t I, typename T>
   struct tuple_leaf {
      T value;

      tuple_leaf() = default;

      template <typename U>
      explicit tuple_leaf(U&& v) : value(forward<U>(v)) {}
   };

   // Base case for empty tuple
   template <>
   class tuple<> {
   public:
      tuple() = default;
   };

   // Recursive case for tuple implementation
   template <typename First, typename... Rest>
   class tuple<First, Rest...> : private tuple_leaf<sizeof...(Rest), First>,
                                 private tuple<Rest...> {
      using FirstLeaf = tuple_leaf<sizeof...(Rest), First>;
      using RestTuple = tuple<Rest...>;

   public:
      tuple() = default;

      template <typename T, typename... Args>
      explicit tuple(T&& first, Args&&... rest)
            : FirstLeaf(forward<T>(first)), RestTuple(forward<Args>(rest)...) {}

      template <size_t I>
      auto& get() & {
         if constexpr (I == sizeof...(Rest)) {
            return static_cast<FirstLeaf&>(*this).value;
         } else {
            return static_cast<RestTuple&>(*this).template get<I>();
         }
      }

      template <size_t I>
      const auto& get() const& {
         if constexpr (I == sizeof...(Rest)) {
            return static_cast<const FirstLeaf&>(*this).value;
         } else {
            return static_cast<const RestTuple&>(*this).template get<I>();
         }
      }
   };

   // tuple_size implementation
   template <typename T>
   struct tuple_size;

   template <typename... Types>
   struct tuple_size<tuple<Types...>> : integral_constant<size_t, sizeof...(Types)> {};

   // tuple_size_v helper
   template <typename T>
   inline constexpr size_t tuple_size_v = tuple_size<T>::value;

   // tuple_element implementation
   template <size_t I, typename T>
   struct tuple_element;

   template <size_t I, typename First, typename... Rest>
   struct tuple_element<I, tuple<First, Rest...>> {
      using type = typename conditional_t<I == 0, type_identity<First>,
                                          tuple_element<I - 1, tuple<Rest...>>>::type;
   };

   // tuple_element_t helper
   template <size_t I, typename T>
   using tuple_element_t = typename tuple_element<I, T>::type;

   // make_index_sequence implementation
   template <size_t... Is>
   struct index_sequence {
      static constexpr size_t size() noexcept { return sizeof...(Is); }
   };

   namespace detail {
      template <size_t N, size_t... Is>
      struct make_index_sequence_helper : make_index_sequence_helper<N - 1, N - 1, Is...> {};

      template <size_t... Is>
      struct make_index_sequence_helper<0, Is...> {
         using type = index_sequence<Is...>;
      };
   } // namespace detail

   template <size_t N>
   using make_index_sequence = typename detail::make_index_sequence_helper<N>::type;

   template <typename... Ts>
   constexpr auto make_tuple(Ts&&... args) {
      return tuple<cxx::decay_t<Ts>...>(cxx::forward<Ts>(args)...);
   }
} // namespace cxx
