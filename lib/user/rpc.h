#pragma once

#include <cxx/hash_map.h>
#include <mimalloc/mimalloc.h>
#include <user/print.h>

#include "cxx/__internal/tuple.h"
#include "user/private/rpc_pack.h"
#include "user/private/rpc_priv.h"
#include "user/syscalls.h"

namespace user::rpc {

   class client {
   public:
      client(tid_t tid) : tid_{tid} {
         send_buf_cap_ = 256;
         rep_buf_cap_ = 256;
         send_buf_ = reinterpret_cast<uint8_t*>(mi_mallocn(send_buf_cap_, sizeof(uint8_t)));
         rep_buf_ = reinterpret_cast<uint8_t*>(mi_mallocn(rep_buf_cap_, sizeof(uint8_t)));
      }

      void set_tid(tid_t tid) { tid_ = tid; }
      tid_t get_tid() const { return tid_; }

      ~client() {
         mi_free(send_buf_);
         mi_free(rep_buf_);
      }

      template <auto Function, typename... Args>
         requires user::internal::is_function_pointer<Function>
      decltype(auto) invoke(Args&&... args) {
         using namespace cxx;
         using namespace user::internal;

         // 1. Do validation on Function and args
         using Traits = function_traits<decltype(Function)>;
         using ArgsTuple = tuple<decay_t<Args>...>;
         using ReturnTy = typename Traits::return_type;
         using FnArgsTuple = typename Traits::args_tuple;
         // 1a. Check argument count
         static_assert(sizeof...(Args) == Traits::arity, "Argument count mismatch");
         // 1b. Check argument types compatibility
         static_assert(are_args_compatible<ArgsTuple, FnArgsTuple>(),
                       "Incompatible argument types");

         // 2. Get function name (available as compile-time constant)
         //    and pack the function hash into the message stream
         constexpr auto func_name = type_name<ns<Function>>();
         constexpr auto func_hash = _hash_sv_cv(func_name);
         MessageStream stream{send_buf_, send_buf_cap_};
         pack<size_t>(stream, func_hash);
         user::log("Invoking function %s # %llX\r\n", func_name.data(), func_hash);

         // 3. Pack the arguments into the message stream
         // FIXME(kevin): We do not support dynamic size pack/unpack yet
         using FTyRef = remove_reference_t<FnArgsTuple>;
         constexpr auto Arity = tuple_size_v<FTyRef>;
         FnArgsTuple tuple = make_tuple(args...);
         [&]<typename Tuple, size_t... I>(Tuple&& t, index_sequence<I...>) {
            (pack<tuple_element_t<I, FTyRef>>(stream, get<I>(t)), ...);
         }(forward<FnArgsTuple>(tuple), make_index_sequence<Arity>{});

         // 4. Send it & wait for reply
         constexpr auto reply_size = pack_size<ReturnTy>();
         assert(reply_size != msg_size_t::dynamic_size,
                "Dynamic message sizes are not supported yet.");
         MessageStream reply{rep_buf_, rep_buf_cap_};
         auto size = syscalls::Send( //
               tid_, stream.data(), stream.size(), reply.data(), reply.capacity());
         assert(size >= 0, "Send failed");

         // 5. Update the stored buffer capacities
         send_buf_ = stream.buffer_;
         send_buf_cap_ = stream.capacity();
         rep_buf_ = reply.buffer_;
         rep_buf_cap_ = reply.capacity();
         return unpack<ReturnTy>(reply);
      }

   private:
      tid_t tid_;
      uint8_t* send_buf_;
      size_t send_buf_cap_;
      uint8_t* rep_buf_;
      size_t rep_buf_cap_;
   };

   class _server_impl {
      typedef int64_t (*handler_t)(tid_t, bool, MessageStream&);

   private:
      friend _server_impl& server();
      _server_impl() : buf_cap_{0}, buf_{nullptr} {}

   public:
      template <auto Function>
         requires user::internal::is_function_pointer<Function>
      void add_handler(bool deferred = false) {
         using namespace user::internal;
         // 1. Grab the function name and hash it
         constexpr auto func_name = type_name<ns<Function>>();
         constexpr auto func_hash = _hash_sv_cv(func_name);

         // 2. Add the handler to the hashmap if it doesn't exist
         if (handlers_.find(func_hash) != nullptr) {
            user::log("Handler for function %s # %llX already exists!\r\n", func_name.data(),
                      func_hash);
            assert(false);
         }
         user::log("Registering handler for function %s # %llX\r\n", func_name.data(), func_hash);
         handlers_.insert(func_hash,
                          cxx::pair<handler_t, bool>(_handler_wrapper<Function>, deferred));

         // 3. Find the size of the function parameter buffer
         using Traits = function_traits<decltype(Function)>;
         using ArgsTuple = typename Traits::args_tuple;
         constexpr auto size = internal::msg_size_from_args<ArgsTuple>(
               cxx::make_index_sequence<cxx::tuple_size_v<ArgsTuple>>{});
         assert(size != msg_size_t::dynamic_size, "Cannot handle dynamic size parameters yet!");

         // 4. Update the maximum parameter buffer size, keeping note that
         // the function hash takes up an entire `size_t` bytes at the start.
         max_param_size_ = cxx::max(max_param_size_, size_t(size) + sizeof(size_t));
      }

      void listen_once() {
         // 1. Allocate or re-allocate the buffer
         if (buf_cap_ != max_param_size_ || !buf_) [[unlikely]] {
            assert(max_param_size_ > 0, "Tried to listen when no handlers are registered");
            user::log("Resizing buffer %lld -> %lld\r\n", buf_cap_, max_param_size_);
            buf_cap_ = max_param_size_;
            mi_free(buf_);
            buf_ = reinterpret_cast<uint8_t*>(mi_mallocn(buf_cap_, sizeof(uint8_t)));
         }

         // 2. Define the receiving buffer and TID
         MessageStream message{buf_, buf_cap_};
         tid_t sender_id = tid_t::INVALID;

         // 3. Unpack the function hash
         auto size = syscalls::Receive(&sender_id, message.data(), message.capacity());
         assert(size >= 0, "Receive failed");
         auto func_hash = unpack<size_t>(message);

         // 4. Find the handler and call it_server
         auto handler = handlers_.find(func_hash);
         if (handler == nullptr) {
            user::log("Handler for function %llX not found!\r\n", func_hash);
            assert(false);
         }
         sender_tid_ = sender_id;
         auto result = handler->value.first(sender_id, handler->value.second, message);
         sender_tid_ = tid_t::INVALID;
         assert(result >= 0, "Reply failed");
         if(buf_cap_ < message.capacity()) {
            max_param_size_ = message.capacity();
         }
         // FIXME(kevin): Check if the message replied was truncated
      }

      /// @brief Grab the TID of the sender we are currently servicing
      /// @return The TID of the sender and -1 if no message is being serviced
      auto sender_tid() const { return sender_tid_; }

   private:
      cxx::HashMap<size_t, cxx::pair<handler_t, bool>> handlers_;
      /// @brief Maximum message size
      size_t max_param_size_;
      /// @brief Capacity of the buffer
      size_t buf_cap_;
      /// @brief Pre allocated buffer of capacity (initially)
      uint8_t* buf_;
      tid_t sender_tid_{tid_t::INVALID};
   };

   /**
    * @brief Grab the global instance of the RPC server
    */
   rpc::_server_impl& server();

} // namespace user::rpc
