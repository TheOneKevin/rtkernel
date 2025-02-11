#pragma once

#include <user/print.h>

#include "user/private/rpc_traits.h"

namespace user::rpc {
   struct Packer {
      template <typename T>
      void pack(T) {
         using namespace user::internal;
         user::print("Packing %s\r\n", type_name<T>().data());
      }
   };

   template <auto T>
   struct ns {};

   class client {
   public:
      client(int64_t tid) : tid_{tid} {}

      template <auto Function, typename... Args>
         requires user::internal::is_function_pointer<Function>
      decltype(auto) invoke(Args&&... args) {
         using namespace user::internal;

         // 1. Do validation on Function and args
         using Traits = function_traits<decltype(Function)>;
         using ArgsTuple = cxx::tuple<cxx::decay_t<Args>...>;
         // 1a. Check argument count
         static_assert(sizeof...(Args) == Traits::arity, "Argument count mismatch");
         // 1b. Check argument types compatibility
         static_assert(are_args_compatible<ArgsTuple, typename Traits::args_tuple>(),
                       "Incompatible argument types");

         // 2. Get function name (available as compile-time constant)
         constexpr auto func_name = type_name<ns<Function>>();

         // 3. Pack the arguments into a binary buffer
         Packer packer{};
         ArgsTuple tuple = cxx::make_tuple(args...);
         [&]<typename Tuple, size_t... I>(Tuple&& tuple, cxx::index_sequence<I...>) {
            (packer.pack(cxx::get<I>(tuple)), ...);
         }(cxx::forward<ArgsTuple>(tuple),
           cxx::make_index_sequence<cxx::tuple_size_v<cxx::remove_reference_t<ArgsTuple>>>{});

         // 4. Send it!
         (void) tid_;

         // 5. Wait for reply & return result

         return func_name;
      }

   private:
      int64_t tid_;
   };

   class server {
   public:
      template <auto Function>
         requires user::internal::is_function_pointer<Function>
      decltype(auto) add_handler() {
         return;
      }
   };

} // namespace user::rpc
