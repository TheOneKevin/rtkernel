// IWYU pragma: private, include "user/rpc.h"
#pragma once

#include <mimalloc.h>

#include <exception>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <unordered_map>

#include "user/print.h"
#include "user/private/rpc_pack.h"
#include "user/private/rpc_traits.h"
#include "user/private/type_name.h"
#include "user/syscalls.h"

//===----------------------------------------------------------------------===//
// Forward declarations
//===----------------------------------------------------------------------===//

namespace user::internal {
   class _server_impl;
}

namespace user::rpc {
   class client;
   internal::_server_impl& server();

   class client_error : public std::exception {
   public:
      client_error(const char* msg) : msg_{msg} {}
      const char* what() const noexcept override { return msg_; }
      ~client_error() = default;

   private:
      const char* const msg_;
   };

   class server_error : public std::exception {
   public:
      server_error(const char* msg) : msg_{msg} {}
      const char* what() const noexcept override { return msg_; }
      ~server_error() = default;

   private:
      const char* const msg_;
   };

   /**
    * @brief Wrapper around type `T` so that `type_name()` can grab the entire
    * type name. For instance, if `T` was a function, we can now grab the name
    * of the function, instead of the anonymous signature.
    */
   template <auto T>
   struct _ns {};
} // namespace user::rpc

//===----------------------------------------------------------------------===//
// RPC client implementation
//===----------------------------------------------------------------------===//

class user::rpc::client final {
public:
   client(tid_t tid) : tid_{tid}, send_buf_{}, resp_buf_{} {}

   void set_tid(tid_t tid) { tid_ = tid; }
   tid_t get_tid() const { return tid_; }

   template <auto Function, typename... Args>
      requires user::internal::is_function_pointer<Function>
   decltype(auto) invoke(Args&&... args) {
      using namespace std;
      using namespace user::internal;

      // 1. Do validation on Function and args
      using ArgsTuple = tuple<decay_t<Args>...>;
      using Traits = function_traits<decltype(Function)>;
      using ReturnTy = typename Traits::return_type;
      using FnArgsTuple = typename Traits::args_tuple;
      using ReturnMBT = MessageBufferTraits<ReturnTy>;

      // 1a. Assemble the arguments
      constexpr auto NumArgsGiven = std::tuple_size_v<ArgsTuple>;
      constexpr auto ReturnSize =
            ReturnMBT::is_message_buffer ? msg_size_t{0} : pack_size<ReturnTy>();
      constexpr auto IsMbt = is_arg0_mb<Function>();
      constexpr auto ArgSize = msg_size_from_args<Function>();

      constexpr bool IsArityMatch = NumArgsGiven == Traits::arity;
      constexpr bool IsArgsCompatible = are_args_compatible<ArgsTuple, FnArgsTuple>();
      constexpr bool IsReturnLegal = ReturnSize != msg_size_t::dynamic_size;
      constexpr bool IsArgsLegal = ArgSize != msg_size_t::dynamic_size;
      constexpr bool IsLegal = IsArityMatch && IsArgsCompatible && IsReturnLegal && IsArgsLegal;

      static_assert(IsArityMatch, "Argument count mismatch");
      if constexpr (IsArityMatch) {
         static_assert(IsArgsCompatible, "Incompatible argument types");
      }
      static_assert(IsReturnLegal, "Dynamic message sized returns are not supported yet");
      static_assert(IsArgsLegal, "Dynamic message sized arguments are not supported yet");

      // 1b. We use C++-17 early-bailout to prevent lots of template errors
      if constexpr (IsLegal) {
         constexpr auto reply_size = pack_size<ReturnTy>();

         // 2a. Grab pointers to the non-allocating buffers by default. Then,
         //     initialize the *_mb_s structs if the args/result is an MB. This
         //     avoids unnecessary heap allocations on this hot path.
         MessageStream resp_mb_s{msg_size_t{0}};
         MessageStream* send_s = &send_buf_;
         MessageStream* resp_s = &resp_buf_;
         if constexpr (ReturnMBT::is_message_buffer) {
            const auto new_size = ReturnMBT::buffer_size;
            resp_mb_s = std::move(MessageStream(msg_size_t{new_size}));
            resp_s = &resp_mb_s;
            resp_s->resize(new_size);
         } else {
            const auto new_size = reply_size + pack_size<error_type_t>();
            resp_s->resize(new_size);
         }
         send_s->resize(8);
         send_s->seek_to(0);

         // 2b. Get function name (available as compile-time constant)
         //     and pack the function hash into the message stream
         constexpr auto func_name = type_name<_ns<Function>>();
         constexpr auto func_hash = _hash_sv_cv(func_name);

         // 3. Send the message, depending on if the argument is a MessageBuffer
         //    or just normally packed arguments
         FnArgsTuple tuple = make_tuple(args...);
         std::shared_ptr<MessageStream> mb_ptr{nullptr};
         if constexpr (IsMbt) {
            // Place the function hash in the metadata spot
            auto mb = std::get<0>(tuple);
            mb.metadata().hash = func_hash;
            mb.metadata().size = mb.size();
            // Grab a reference to the buffer in case it disappears
            mb_ptr = mb.stream_ref_;
            // Send the send stream to this
            send_s = mb.stream_;
         } else {
            // Pack the function hash into the message stream
            pack<size_t>(*send_s, func_hash);
            // Pack the arguments into the message stream
            using FTyRef = remove_reference_t<FnArgsTuple>;
            constexpr auto Arity = tuple_size_v<FTyRef>;
            [&]<typename Tuple, size_t... I>(Tuple&& t, index_sequence<I...>) {
               (pack<tuple_element_t<I, FTyRef>>(*send_s, get<I>(t)), ...);
            }(forward<FnArgsTuple>(tuple), make_index_sequence<Arity>{});
         }

         // 4. Send it & wait for reply + check syscall status + RPC error
         const auto syscall_status = syscalls::Send( //
               tid_, send_s->data(), send_s->size(), resp_s->data(), resp_s->capacity());
         resp_s->seek_to(0);
         const auto reply_error = unpack<error_type_t>(*resp_s);
         if (syscall_status <= 0 && log_errors_) {
            user::log("%s call failed\r\n", std::string{func_name}.c_str());
            throw client_error{"Negative syscall return"};
         }
         if (reply_error != error_type_t::OK) {
            throw client_error{"Message buffer error flag set"};
         }

         // 5. Return, depending on if the ReturnTy is a MessageBuffer<>
         if constexpr (ReturnMBT::is_message_buffer) {
            // Since the reply buffer is allocated, we move MessageStream onto
            // the heap and return a MessageBuffer view into it
            MessageBuffer<ReturnMBT::N> res{std::move(resp_mb_s)};
            res.resize(res.metadata().size);
            return res;
         } else {
            return unpack<ReturnTy>(*resp_s);
         }
      }

      // Just something to escape without returning
      throw std::runtime_error{"This shouldn't happen here."};
   }

   void silence_all_logs() { log_errors_ = false; }

private:
   tid_t tid_;
   MessageStream send_buf_;
   MessageStream resp_buf_;
   bool log_errors_ = true;
};

//===----------------------------------------------------------------------===//
// RPC server implementation
//===----------------------------------------------------------------------===//

class user::internal::_server_impl final {
   typedef int64_t (*handler_t)(tid_t, bool, rpc::MessageStream&);

private:
   friend _server_impl& rpc::server();
   _server_impl() : handlers_{}, stream{}, sender_tid_{tid_t::INVALID} {}

public:
   template <auto Function, auto Deferred>
      requires(is_function_pointer<Function> && is_function_pointer<Deferred>)
   void add_deferred() {
      if constexpr (check_handler_type<Function, Deferred, true>()) {
         add<Function, Deferred>(true);
      }
   }

   template <auto Function>
      requires is_function_pointer<Function>
   void add_handler() {
      if constexpr (check_handler_type<Function, Function, false>()) {
         add<Function>(false);
      }
   }

   void listen_once() {
      // 1. Define the receiving buffer and TID
      tid_t sender_id = tid_t::INVALID;
      stream.resize(stream_capacity);
      auto size = syscalls::Receive(&sender_id, stream.data(), stream.capacity());
      if (size < 0) {
         throw rpc::server_error{"Receive() returned negative status code"};
      } else if (size < 8) {
         throw rpc::server_error{"Malformed packet, packet too small"};
      }
      stream.resize(size);
      stream.seek_to(0);

      // 2. Unpack & find the handler
      auto func_hash = unpack<size_t>(stream);
      auto handler = handlers_.find(func_hash);
      if (handler == handlers_.end()) {
         user::log("Handler for function %zX not found!\r\n", func_hash);
         throw rpc::server_error{"Handler for function not found!"};
      }

      // 3. Call the handler, catching any handler exceptions (and bouncing it
      // back to the client as an error code).
      const auto [fn, is_deferred] = handler->second;
      sender_tid_ = sender_id;
      int64_t result = 0;
      try {
         result = fn(sender_id, is_deferred, stream);
      } catch (std::exception& e) {
         user::log("Caught exception when listening: %s\r\n", e.what());
         // If the send fails, let's send an error because the caller is
         // waiting for a response
         stream.resize(sizeof(error_type_t));
         stream.seek_to(0);
         pack<error_type_t>(stream, error_type_t{1});
         result = user::syscalls::Reply(sender_id, stream.data(), stream.size());
      }
      sender_tid_ = tid_t::INVALID;
      if (result < 0) {
         throw rpc::server_error{"Reply() returned negative status code"};
      }
      // FIXME(kevin): Check if the message replied was truncated
   }

   /// @brief Grab the TID of the sender we are currently servicing
   /// @return The TID of the sender and -1 if no message is being serviced
   auto sender_tid() const { return sender_tid_; }

public:
   /**
    * @brief
    * Special-case _defer_reply<void> handling. See the regular
    * _defer_reply<T> function for details.
    */
   template <typename ReturnTy>
      requires std::is_void_v<ReturnTy>
   static int64_t _defer_reply(tid_t tid) noexcept {
      using namespace user::rpc;
      MessageStream reply{};
      reply.resize(pack_size<error_type_t>());
      pack<error_type_t>(reply, error_type_t::OK);
      return user::syscalls::Reply(tid, reply.data(), reply.size());
   }

   /**
    * @brief Reply to the given `tid` and stuff the reply buffer with `result`
    * (following the message packing protocols). This will return what the Reply
    * system call returns.
    */
   template <typename ReturnTy>
      requires(!std::is_void_v<ReturnTy>)
   static int64_t _defer_reply(tid_t tid, ReturnTy&& result) noexcept {
      using namespace user::rpc;
      using ReturnMBT = MessageBufferTraits<ReturnTy>;
      if constexpr (ReturnMBT::is_message_buffer) {
         constexpr auto ReplyCap = ReturnMBT::buffer_size;
         result.metadata().error = error_type_t::OK;
         result.metadata().size = result.size();
         return user::syscalls::Reply(tid, result.stream_->buffer_, ReplyCap);
      } else {
         constexpr auto ReplySize = pack_size<ReturnTy>() + pack_size<error_type_t>();
         MessageStream reply{ReplySize};
         reply.resize(0);
         reply.seek_to(0);
         pack<error_type_t>(reply, error_type_t::OK);
         pack<ReturnTy>(reply, result);
         return user::syscalls::Reply(tid, reply.data(), reply.size());
      }
   }

private:
   template <auto Function, auto Deferred, bool def /* is deferred? */>
      requires(is_function_pointer<Function> && is_function_pointer<Deferred>)
   static constexpr bool check_handler_type() {
      // Check to see if Deferred is compatible with Function
      using FTraits = function_traits<decltype(Function)>;
      using FArgsTuple = typename FTraits::args_tuple;
      using DTraits = function_traits<decltype(Deferred)>;
      using DArgsTuple = typename DTraits::args_tuple;
      using DReturnTy = typename DTraits::return_type;

      constexpr auto ArgSize = msg_size_from_args<Function>();

      // Name the conditions we're checking for maximum readability
      constexpr bool IsDeferredReturnVoid = def ? std::is_void_v<DReturnTy> : true;
      constexpr bool IsDeferredArityMatch = FTraits::arity == DTraits::arity;
      constexpr bool IsDeferredArgsCompatible = are_args_compatible<FArgsTuple, DArgsTuple>();
      constexpr bool IsArgsLegalSize = ArgSize != rpc::msg_size_t::dynamic_size;
      constexpr bool IsArgsLegal = are_args_legal<FArgsTuple>();

      // static-assert to display the errors
      static_assert(IsDeferredReturnVoid, "Deferred function must return void");
      static_assert(IsDeferredArityMatch,
                    "Argument count mismatch - Deferred function must have the same arguments");
      static_assert(IsDeferredArgsCompatible,
                    "Incompatible argument types - Deferred function must have the same arguments");
      static_assert(IsArgsLegalSize, "Handler has illegal dynamic sized arguments");
      static_assert(IsArgsLegal, "Handler has illegal argument types");

      // Early bail-out signal to avoid extra template errors
      return IsDeferredReturnVoid && IsDeferredArityMatch && IsDeferredArgsCompatible &&
             IsArgsLegal;
   }

   template <auto Function>
      requires is_function_pointer<Function>
   void presize_buffers() {
      // 1. Find the size of the function parameter and return buffers
      using Traits = function_traits<decltype(Function)>;
      using ArgsTuple = typename Traits::args_tuple;
      using ReturnTy = typename Traits::return_type;
      using ReturnMBT = rpc::MessageBufferTraits<ReturnTy>;
      constexpr auto total_param_size = size_t(msg_size_from_args<Function>());
      constexpr auto total_ret_size =
            ReturnMBT::is_message_buffer
                  ? ReturnMBT::N
                  : size_t(rpc::pack_size<ReturnTy>()) + sizeof(error_type_t);
      constexpr auto total_buf_size = std::max(total_ret_size, total_param_size);

      // 2. Update the maximum parameter buffer size
      stream_capacity = std::max(stream_capacity, total_buf_size);
   }

   template <auto Function, auto Deferred = Function>
      requires(is_function_pointer<Function> && is_function_pointer<Deferred>)
   void add(bool defer) {
      // 1. Grab the function name and hash it
      constexpr auto func_name = type_name<rpc::_ns<Function>>();
      constexpr auto func_hash = _hash_sv_cv(func_name);
      static constexpr size_t prefix_len = sizeof("user::rpc::_ns<&");
      auto name_str_v = func_name.substr(prefix_len - 1, func_name.length() - prefix_len);
      std::string name_str{name_str_v};
      // 2. Add the handler to the hashmap if it doesn't exist
      if (handlers_.find(func_hash) != handlers_.end()) {
         user::log("Handler for function %s # %zX already exists!\r\n", name_str.c_str(),
                   func_hash);
         throw rpc::server_error{"Handler for function already exists"};
      }
      if (!name_str.starts_with("user::internal::")) {
         user::log("%s # %zX\r\n", name_str.c_str(), func_hash);
      }
      // 3. Last sanity check before the _handler_wrapper<> is instantiated
      handlers_[func_hash] = std::pair<handler_t, bool>(_handler_wrapper<Deferred>, defer);
      presize_buffers<Function>();
   }

   /**
    * @brief Wrapper to call the actual handler, given by `Function`, when
    * a message arrives in the message stream `message`. The parameters
    * will be in the stream, and need to be unpacked, before forwarding
    * them to the function.
    */
   template <auto Function>
      requires is_function_pointer<Function>
   static int64_t _handler_wrapper(tid_t tid, bool defer, rpc::MessageStream& params) {
      using namespace std;
      using Traits = function_traits<decltype(Function)>;
      using ArgsTuple = Traits::args_tuple;
      using ReturnTy = typename Traits::return_type;
      params.seek_to(8);
      if (defer) {
         unpack_and_invoke<Function>(params);
         return 0;
      } else {
         if constexpr (std::is_void_v<ReturnTy>) {
            unpack_and_invoke<Function>(params);
            return _defer_reply<void>(tid);
         } else {
            return _defer_reply<ReturnTy>( //
                  tid, forward<ReturnTy>(unpack_and_invoke<Function>(params)));
         }
      }
   }

private:
   std::unordered_map<size_t, std::pair<handler_t, bool>> handlers_;
   rpc::MessageStream stream;
   tid_t sender_tid_;
   size_t stream_capacity = 0;
};
