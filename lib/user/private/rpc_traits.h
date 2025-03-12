// IWYU pragma: private, include "user/rpc.h"
#pragma once

#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "user/private/rpc_pack.h"

namespace user::internal {
   // Type trait to check if types are compatible (can be converted)
   template <typename From, typename To>
   using is_compatible = std::is_convertible<std::remove_cvref_t<From>, std::remove_cvref_t<To>>;

   // Primary template for function traits
   template <typename T>
   struct function_traits;

   // Specialization for regular functions
   template <typename R, typename... Args>
   struct function_traits<R (*)(Args...)> {
      using return_type = R;
      using args_tuple = std::tuple<Args...>;
      static constexpr size_t arity = sizeof...(Args);

      template <size_t N>
      using arg_type = std::tuple_element_t<N, args_tuple>;
   };

   // Specialization for member functions
   template <class C, typename R, typename... Args>
   struct function_traits<R (C::*)(Args...)> : function_traits<R (*)(C*, Args...)> {};

   // Specialization for const member functions
   template <class C, typename R, typename... Args>
   struct function_traits<R (C::*)(Args...) const> : function_traits<R (*)(C const*, Args...)> {};

   // Helper to check if all argument types are compatible
   template <typename U, typename V, size_t... I>
   constexpr bool are_args_compatible_impl(std::index_sequence<I...>) {
      return (is_compatible<std::tuple_element_t<I, U>, std::tuple_element_t<I, V>>::value && ...);
   }

   // Checks if the two tuples of argument types are compatible
   template <typename U, typename V>
   constexpr bool are_args_compatible() {
      return std::tuple_size_v<U> == std::tuple_size_v<V> &&
             are_args_compatible_impl<U, V>(std::make_index_sequence<std::tuple_size_v<U>>{});
   }

   // Helper to check if all argument types are legal
   template <typename U, size_t... I>
   constexpr bool are_args_legal_impl(std::index_sequence<I...>) {
      return (std::is_default_constructible_v<std::tuple_element_t<I, U>> && ...);
   }

   // Checks if the all argument types are legal
   template <typename U>
   constexpr bool are_args_legal() {
      return are_args_legal_impl<U>(std::make_index_sequence<std::tuple_size_v<U>>{});
   }

   // Decays the type of the functor `V` into it's non-ref non-ptr type
   template <auto V>
   using decay_functor = typename std::remove_pointer_t<std::decay_t<decltype(V)>>;

   // Checks if the given `V` has type of a functor
   template <auto V>
   concept is_function_pointer = std::is_function_v<decay_functor<V>> ||
                                 std::is_member_function_pointer_v<decay_functor<V>>;

   // Checks if the given `V` is a void(...) function
   template <auto V>
   concept is_void_function = is_function_pointer<V> &&
                              std::is_void_v<typename function_traits<decltype(V)>::return_type>;

   // FNV-1a hash function taking a string_view and returning compile-time the hash
   constexpr size_t _hash_sv_cv(std::string_view str) {
      size_t hash_basis = 14695981039346656037ULL;
      for (auto i = 0U; i < str.size(); i++) {
         hash_basis ^= static_cast<unsigned char>(str[i]);
         hash_basis *= 1099511628211ULL;
      }
      return hash_basis;
   }

   // Helper to get message pack size of tuple elements at compile time
   template <typename Tuple, size_t... Is>
   constexpr rpc::msg_size_t msg_size_from_args_impl(std::index_sequence<Is...>) {
      return (rpc::pack_size<std::tuple_element_t<Is, Tuple>>() + ... + rpc::msg_size_t(0));
   }

   // Unpack the given tuple and invoke the function
   template <auto Function, typename Tuple, size_t... I>
   auto unpack_and_invoke_impl(rpc::MessageStream& stream, Tuple&&, std::index_sequence<I...>) {
      return Function(unpack<std::tuple_element_t<I, std::remove_reference_t<Tuple>>>(stream)...);
   }

   // Determines if there's 1 argument, and it is a MessageBuffer
   template <auto F>
      requires(function_traits<decltype(F)>::arity == 1)
   static constexpr bool is_arg0_mb() {
      return rpc::MessageBufferTraits<std::tuple_element_t<
            0, typename function_traits<decltype(F)>::args_tuple>>::is_message_buffer;
   }

   template <auto F>
      requires(function_traits<decltype(F)>::arity != 1)
   static constexpr bool is_arg0_mb() {
      return false;
   }

   // Given the function, grab the argument size, including handling if arg0 is MBT
   template <auto Function>
      requires is_function_pointer<Function>
   constexpr rpc::msg_size_t msg_size_from_args() {
      using Traits = function_traits<decltype(Function)>;
      using T = typename Traits::args_tuple;
      if constexpr (is_arg0_mb<Function>()) {
         using Arg0 = std::tuple_element_t<0, T>;
         using Arg0MBT = rpc::MessageBufferTraits<Arg0>;
         return rpc::msg_size_t{Arg0MBT::N};
      } else {
         return msg_size_from_args_impl<T>(std::make_index_sequence<std::tuple_size_v<T>>{}) +
                /* Add the function hash to the size here */
                rpc::msg_size_t{sizeof(uint64_t)};
      }
   }

   // Wrapper to simplify calling unpack_and_invoke_impl(...)
   template <auto Function>
   auto unpack_and_invoke(rpc::MessageStream& stream) {
      using Traits = function_traits<decltype(Function)>;
      using ArgsTuple = Traits::args_tuple;
      // First, we must check if the argument is an MBT? If so, handle specially
      if constexpr (is_arg0_mb<Function>()) {
         std::tuple_element_t<0, ArgsTuple> buf{std::move(stream)};
         buf.resize(buf.metadata().size);
         return Function(buf);
      } else {
         return unpack_and_invoke_impl<Function>(
               stream, ArgsTuple{}, std::make_index_sequence<std::tuple_size_v<ArgsTuple>>{});
      }
   }
} // namespace user::internal