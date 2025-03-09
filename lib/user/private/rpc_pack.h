// IWYU pragma: private, include "user/rpc.h"
#pragma once

#include <cxx/utility.h>

#include <memory>
#include <stdexcept>
#include <type_traits>

namespace user::internal {
   class _server_impl;

   /**
    * @brief ...
    */
   enum class error_type_t : uint16_t { OK = 0 };
} // namespace user::internal

namespace user::rpc {

   class client;
   class MessageStream;

   //===-------------------------------------------------------------------===//
   // msg_size_t declaration
   //===-------------------------------------------------------------------===//

   /**
    * @brief Custom type that degenerates to `size_t` but with a custom
    * value of `dynamic_size` to indicate the message has no compile-time size.
    */
   enum class msg_size_t : size_t { dynamic_size = (size_t)0xffffffff'ffffffff };

   /**
    * @brief Saturating add operator for msg_size_t. Will return `dynamic_size`
    * if either of the operands are `dynamic_size`. This avoids overflow.
    */
   constexpr msg_size_t operator+(msg_size_t a, msg_size_t b) {
      if (a == msg_size_t::dynamic_size || b == msg_size_t::dynamic_size) {
         return msg_size_t::dynamic_size;
      }
      return msg_size_t(size_t(a) + size_t(b));
   }

   //===-------------------------------------------------------------------===//
   // Template declarations
   //===-------------------------------------------------------------------===//

   template <typename T>
   constexpr msg_size_t pack_size() {
      return msg_size_t::dynamic_size;
   }

   template <typename T>
   void pack(MessageStream& stream, T value);

   template <typename T>
   T unpack(MessageStream& stream);

   //===-------------------------------------------------------------------===//
   // MessageStream declaration
   //===-------------------------------------------------------------------===//

   class MessageStream {
   private:
      friend internal::_server_impl;
      friend client;
      MessageStream(uint8_t* buffer, size_t capacity)
            : buffer_{buffer}, loc_{0}, size_{0}, capacity_{capacity}, own_buf_{false} {}

   public:
      MessageStream(msg_size_t capacity = msg_size_t{32});
      MessageStream(MessageStream&& other) noexcept;
      MessageStream& operator=(MessageStream&& other) noexcept;
      DELETE_COPY(MessageStream);
      ~MessageStream();
      /// @brief Alloc `N` bytes in the buffer, and return the start of the alloc.
      uint8_t* allocate(size_t N);
      /// @brief Read `N` bytes, and return the start of the read.
      uint8_t* read(size_t N);
      /// @brief Get the pointer to the start of the buffer
      auto data() { return buffer_; }
      /// @brief Get the size of this buffer
      auto size() const { return size_; }
      /// @brief Get the size of the underlying memory buffer
      auto capacity() const { return capacity_; }
      /// @brief Move the r/w/ pointer to equal `place`
      void seek_to(size_t place);
      /// @brief Set the buffer's size to `new_size`
      void resize(msg_size_t new_size) { resize(size_t(new_size)); }
      /// @brief Set the buffer's size to `new_size`
      void resize(size_t new_size);
      /// @brief Set if the internal buffer capacity can be resized
      void set_resizable(bool resizable) { resizable_ = resizable; }

   private:
      uint8_t* buffer_;
      size_t loc_;
      size_t size_;
      size_t capacity_;
      bool own_buf_;
      bool resizable_;
   };

   //===-------------------------------------------------------------------===//
   // MessageView declaration
   //===-------------------------------------------------------------------===//

   template <size_t N>
      requires(N > 8)
   class MessageBuffer final {
      friend class rpc::client;
      friend class internal::_server_impl;

   private:
      using error_type_t = user::internal::error_type_t;
      using StreamPtr = std::shared_ptr<MessageStream>;
      using SizeTy = uint16_t;
      using ChannelTy = int16_t;
      struct Metadata {
         union {
            internal::error_type_t error;
            uint64_t hash;
         };
         SizeTy size;
         ChannelTy channel;
      };
      static constexpr auto MetadataSize = sizeof(Metadata);
      static_assert(N > MetadataSize);

   public:
      static constexpr auto TotalBufSize = N;
      static constexpr auto DataBufSize = N - MetadataSize;

   public:
      MessageBuffer() : MessageBuffer{MessageStream{msg_size_t{TotalBufSize}}} {}

      MessageBuffer(StreamPtr ptr) : stream_ref_{ptr}, stream_{ptr.get()} {
         if (ptr == nullptr) {
            throw std::invalid_argument{"Cannot build MessageBuffer with a null stream pointer"};
         }
         stream_->set_resizable(true);
         if (stream_->capacity() < TotalBufSize) {
            stream_->resize(TotalBufSize);
         }
         stream_->set_resizable(false);
         stream_->resize(MetadataSize);
         stream_->seek_to(MetadataSize);
      }

      MessageBuffer(MessageStream&& stream) {
         stream_ref_ = std::make_shared<MessageStream>(std::forward<MessageStream>(stream));
         stream_ = stream_ref_.get();
         stream_->set_resizable(true);
         if (stream_->capacity() < TotalBufSize) {
            stream_->resize(TotalBufSize);
         }
         stream_->set_resizable(false);
         stream_->resize(MetadataSize);
         stream_->seek_to(MetadataSize);
      }
      /// @brief Gets the start of the data buffer
      auto data() const { return stream_->data() + MetadataSize; }
      /// @brief Append array of size `sz` at `data` into the buffer. Will resize.
      void append(void const* data, size_t sz) {
         const auto new_size = size() + sz;
         if (new_size > capacity()) {
            throw std::out_of_range{"Out of range append"};
         }
         auto top = this->data() + size();
         memcpy(top, data, sz);
         resize(new_size);
      }
      /// @brief Insert 1 character of `data` into the buffer
      void append(const char data) { append(&data, 1); }
      /// @brief Returns the size of the data
      auto size() const { return stream_->size() - MetadataSize; }
      /// @brief Returns the effective capacity (<= N)
      constexpr auto capacity() const { return DataBufSize; }
      /// @brief Returns true if no more data can be added to the buffer
      bool full() const { return size() == DataBufSize; }
      /// @brief Resize so that .size() returns `new_size`
      void resize(size_t new_size) {
         stream_->resize(new_size + MetadataSize);
         stream_->seek_to(0);
      }
      /// @brief Gets the location of the metadata in the buffer
      auto& metadata() { //
         return *reinterpret_cast<Metadata*>(stream_->data());
      }

   private:
      StreamPtr stream_ref_;
      MessageStream* stream_;
   };

   // Primary template for MessageBufferTraits (matches any type)
   template <typename T>
   struct MessageBufferTraits {
      static constexpr bool is_message_buffer = false;
      static constexpr std::size_t N = 0;
      static constexpr std::size_t buffer_size = 0;
   };

   // Specialization for MessageBuffer<N> types
   template <size_t _N>
   struct MessageBufferTraits<rpc::MessageBuffer<_N>> {
      static constexpr bool is_message_buffer = true;
      static constexpr std::size_t N = _N;
      static constexpr std::size_t buffer_size = rpc::MessageBuffer<N>::TotalBufSize;
   };

   //===-------------------------------------------------------------------===//
   // Template specialization of pack functions
   //===-------------------------------------------------------------------===//

   template <typename T>
      requires std::is_trivially_copyable_v<T>
   constexpr msg_size_t pack_size() {
      return msg_size_t{sizeof(T)};
   }

   template <>
   constexpr msg_size_t pack_size<void>() {
      return msg_size_t{0};
   }

   template <typename T>
   void pack(MessageStream& stream, T value) {
      constexpr auto sz = pack_size<T>();
      static_assert(sz != msg_size_t::dynamic_size);
      auto* buf = reinterpret_cast<T*>(stream.allocate(size_t(sz)));
      *buf = value;
   }

   template <typename T>
      requires(!std::is_void_v<T>)
   T unpack(MessageStream& stream) {
      constexpr auto sz = pack_size<T>();
      static_assert(sz != msg_size_t::dynamic_size);
      auto* buf = reinterpret_cast<T*>(stream.read(size_t(sz)));
      return *buf;
   }

   template <typename T>
      requires std::is_void_v<T>
   void unpack(MessageStream& stream) {
      (void)stream;
   }
} // namespace user::rpc
