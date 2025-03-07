#pragma once

#include "user/private/rpc_impl.h"
#include "user/rpc.h"

//===----------------------------------------------------------------------===//
// Class and function declarations
//===----------------------------------------------------------------------===//

namespace user::rpc {

   /**
    * @brief The RPC client.
    */
   class client;

   /**
    * @brief Defers the reply to a void(...) function. Returns the status of Reply().
    */
   template <auto Function>
      requires internal::is_void_function<Function>
   auto defer_reply(tid_t tid) {
      using server = internal::_server_impl;
      return server::_defer_reply<void>(tid);
   }

   /**
    * @brief Defers the reply to a non-void function. Returns the status of Reply().
    */
   template <auto Function, typename T>
      requires(internal::is_function_pointer<Function> && !internal::is_void_function<Function>)
   auto defer_reply(tid_t tid, T&& result) {
      using namespace user::internal;
      using server = internal::_server_impl;
      using Traits = function_traits<decltype(Function)>;
      using ReturnTy = typename Traits::return_type;

      constexpr bool IsReturnCompatible = is_compatible<T, ReturnTy>::value;
      static_assert(IsReturnCompatible, "Return type not compatible");

      if constexpr (IsReturnCompatible) {
         return server::_defer_reply<ReturnTy>(tid, std::forward<ReturnTy>(result));
      }
      throw std::runtime_error{"This shouldn't happen here."};
   }

   /**
    * @brief Wrapper around the raw defer_reply<T> where T can be what you want.
    */
   template <typename T>
   auto defer_reply_unsafe(tid_t tid, T&& result) {
      using server = internal::_server_impl;
      return server::_defer_reply<T>(tid, std::forward<T>(result));
   }

   /**
    * @brief Grab the global instance of the RPC server
    */
   internal::_server_impl& server();

   /**
    * @brief Grabs the client to communicate to the name server
    */
   client& nsclient();

} // namespace user::rpc
