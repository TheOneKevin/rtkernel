#pragma once

#include <cxx/hash_map.h>
#include <user/print.h>

#include "user/private/rpc_pack.h"
#include "user/private/rpc_priv.h"
#include "user/syscalls.h"

namespace user::rpc {

   template <auto T>
   struct ns {};

   class client {
   public:
      constexpr client(int64_t tid) : tid_{tid} {}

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
         //    and pack the function hash into the message stream
         constexpr auto func_name = type_name<ns<Function>>();
         constexpr auto func_hash = _hash_sv_cv(func_name);
         MessageStream stream{};
         pack(stream, func_hash);

         // 3. Pack the arguments into the message stream
         // FIXME(kevin): We do not support dynamic size pack/unpack yet
         ArgsTuple tuple = cxx::make_tuple(args...);
         [&]<typename Tuple, size_t... I>(Tuple&& tuple, cxx::index_sequence<I...>) {
            (pack(stream, cxx::get<I>(tuple)), ...);
         }(cxx::forward<ArgsTuple>(tuple),
           cxx::make_index_sequence<cxx::tuple_size_v<cxx::remove_reference_t<ArgsTuple>>>{});

         // 4. Send it & wait for reply
         MessageStream reply{pack_size<typename Traits::return_type>()};
         auto size = syscalls::Send(tid_, stream.data(), stream.size(), reply.data(), reply.size());
         assert(size >= 0, "Send failed");

         // 5. Return!
         return unpack<typename Traits::return_type>(reply);
      }

   private:
      int64_t tid_;
   };

   class server {
      typedef void (*handler_t)(MessageStream&);

   public:
      template <auto Function>
         requires user::internal::is_function_pointer<Function>
      void add_handler() {
         using namespace user::internal;
         // 1. Grab the function name and hash it
         constexpr auto func_name = type_name<ns<Function>>();
         constexpr auto func_hash = _hash_sv_cv(func_name);

         // 2. Add the handler to the hashmap if it doesn't exist
         if (handlers_.find(func_hash) != nullptr) {
            user::print("Handler for function %s # %lld already exists!\r\n", func_name, func_hash);
            assert(false);
         }
         handlers_.insert(func_hash, _handler_wrapper<Function>);

         // 3. Find the size of the function parameter buffer
         using Traits = function_traits<decltype(Function)>;
         using ArgsTuple = typename Traits::args_tuple;
         constexpr auto size = internal::msg_size_from_args<ArgsTuple>(
               cxx::make_index_sequence<cxx::tuple_size_v<ArgsTuple>>{});
         assert(size != msg_size_t::dynamic_size, "Cannot handle dynamic size parameters yet!");
         max_param_size_ = cxx::max(max_param_size_, size_t(size));
      }

      void listen_once() {
         // 1. If the reply buffer is not created, create it
         if (!buf_) [[unlikely]] {
            assert(max_param_size_ != 0, "No handlers registered yet!");
            buf_ = new uint8_t[max_param_size_];
         }

         // 2. Define the receiving buffer and TID
         MessageStream message{buf_, max_param_size_};
         syscalls::tid_t sender_id = -1;

         // 3. Unpack the function hash
         auto size = syscalls::Receive(&sender_id, buf_, max_param_size_);
         assert(size >= 0, "Receive failed");
         auto func_hash = unpack<size_t>(message);

         // 4. Find the handler and call it
         auto handler = handlers_.find(func_hash);
         if (handler == nullptr) {
            user::print("Handler for function # %lld not found!\r\n", func_hash);
            assert(false);
         }
         handler->value(message);
      }

   private:
      cxx::HashMap<size_t, handler_t> handlers_;
      /// @brief Max size of the static parameter buffer for receiving messages
      size_t max_param_size_{0};
      /// @brief Pre allocated buffer of size max_param_size_
      uint8_t* buf_{nullptr};
      // FIXME(kevin): Add way to grab the client ID we are currently servicing
   };

} // namespace user::rpc
