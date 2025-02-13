#include <cxx/array.h>
#include <cxx/string_view.h>
#include <cxx/type_traits.h>
#include <cxx/utility.h>
#include <stddef.h>

#include "user/private/rpc_pack.h"
#include "user/syscalls.h"

namespace user::rpc {

   /**
    * @brief Wrapper around type `T` so that `type_name()` can grab the entire
    * type name. For instance, if `T` was a function, we can now grab the name
    * of the function, instead of the anonymous signature.
    */
   template <auto T>
   struct ns {};

} // namespace user::rpc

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

   template <typename T>
   constexpr auto type_name() -> cxx::string_view {
      constexpr auto& value = type_name_holder<T>::value;
      return cxx::string_view{value.data(), value.size()};
   }

   // Type trait to check if types are compatible (can be converted)
   template <typename From, typename To>
   using is_compatible = cxx::is_convertible<cxx::remove_cvref_t<From>, cxx::remove_cvref_t<To>>;

   // Primary template for function traits
   template <typename T>
   struct function_traits;

   // Specialization for regular functions
   template <typename R, typename... Args>
   struct function_traits<R (*)(Args...)> {
      using return_type = R;
      using args_tuple = cxx::tuple<Args...>;
      static constexpr size_t arity = sizeof...(Args);

      template <size_t N>
      using arg_type = cxx::tuple_element_t<N, args_tuple>;
   };

   // Specialization for member functions
   template <class C, typename R, typename... Args>
   struct function_traits<R (C::*)(Args...)> : function_traits<R (*)(C*, Args...)> {};

   // Specialization for const member functions
   template <class C, typename R, typename... Args>
   struct function_traits<R (C::*)(Args...) const> : function_traits<R (*)(C const*, Args...)> {};

   // Helper to check if all argument types are compatible
   template <typename U, typename V, size_t... I>
   constexpr bool are_args_compatible_impl(cxx::index_sequence<I...>) {
      return (is_compatible<cxx::tuple_element_t<I, U>, cxx::tuple_element_t<I, V>>::value && ...);
   }

   // Checks if the two tuples of argument types are compatible
   template <typename U, typename V>
   constexpr bool are_args_compatible() {
      static_assert(cxx::tuple_size_v<U> == cxx::tuple_size_v<V>, "Argument count mismatch");
      return are_args_compatible_impl<U, V>(cxx::make_index_sequence<cxx::tuple_size_v<U>>{});
   }

   // Decays the type of the functor `V` into it's non-ref non-ptr type
   template <auto V>
   using decay_functor = typename cxx::remove_pointer_t<cxx::decay_t<decltype(V)>>;

   // Checks if the given `V` has type of a functor
   template <auto V>
   concept is_function_pointer = cxx::is_function_v<decay_functor<V>> ||
                                 cxx::is_member_function_pointer_v<decay_functor<V>>;

   // FNV-1a hash function taking a string_view and returning compile-time the hash
   constexpr size_t _hash_sv_cv(cxx::string_view str) {
      size_t hash_basis = 14695981039346656037ULL;
      for (auto i = 0U; i < str.size(); i++) {
         hash_basis ^= static_cast<unsigned char>(str[i]);
         hash_basis *= 1099511628211ULL;
      }
      return hash_basis;
   }

   // Helper to get message pack size of tuple elements at compile time
   template <typename Tuple, size_t... Is>
   constexpr rpc::msg_size_t msg_size_from_args(cxx::index_sequence<Is...>) {
      return (rpc::pack_size<cxx::tuple_element_t<Is, Tuple>>() + ... + rpc::msg_size_t(0));
   }

   [[maybe_unused]]
   static void print_string_view(cxx::string_view str) {
      // FIXME(kevin): We should figure out how to print string_view
      char* c_str = new char[str.size() + 1];
      cxx::memcpy(c_str, str.data(), str.size());
      c_str[str.size()] = 0;
      user::print("%s", c_str);
      delete[] c_str;
   }

   /**
    * @brief ...
    */
   template <auto Function, typename Tuple, size_t... I>
   auto unpack_and_invoke(rpc::MessageStream& stream, Tuple&&, cxx::index_sequence<I...>) {
      return Function(unpack<cxx::tuple_element_t<I, cxx::remove_reference_t<Tuple>>>(stream)...);
   }

   [[maybe_unused]]
   static void print_string_view(cxx::string_view str) {
      // FIXME(kevin): We should figure out how to print string_view
      char* c_str = new char[str.size() + 1];
      cxx::memcpy(c_str, str.data(), str.size());
      c_str[str.size()] = 0;
      user::print("%s", c_str);
      delete[] c_str;
   }

   /**
    * @brief ...
    */
   template <auto Function, typename Tuple, size_t... I>
   auto unpack_and_invoke(rpc::MessageStream& stream, Tuple&&, cxx::index_sequence<I...>) {
      return Function(unpack<cxx::tuple_element_t<I, cxx::remove_reference_t<Tuple>>>(stream)...);
   }

   /**
    * @brief Wrapper to call the actual handler, given by `Function`, when
    * a message arrives in the message stream `message`. The parameters
    * will be in the stream, and need to be unpacked, before forwarding
    * them to the function.
    */
   template <auto Function>
      requires user::internal::is_function_pointer<Function>
   int64_t _handler_wrapper(syscalls::tid_t tid, rpc::MessageStream& message) {
      using Traits = function_traits<decltype(Function)>;
      using ArgsTuple = Traits::args_tuple;
      using ReturnTy = typename Traits::return_type;
      constexpr auto fn_name = type_name<rpc::ns<Function>>();
      user::print("Server invoked: ");
      print_string_view(fn_name);
      user::print("\r\n");
      rpc::MessageStream reply{rpc::pack_size<ReturnTy>()};
      rpc::pack<ReturnTy>(reply, unpack_and_invoke<Function>(
                                       message, ArgsTuple{},
                                       cxx::make_index_sequence<cxx::tuple_size_v<ArgsTuple>>{}));
      return user::syscalls::Reply(tid, reply.data(), reply.size());
   }

} // namespace user::internal