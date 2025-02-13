#pragma once

#include <cxx/string_view.h>
#include <cxx/type_traits.h>
#include <cxx/utility.h>
#include <stddef.h>
#include <stdint.h>
#include <user/assert.h>

namespace user::rpc {

   class client;
   class server;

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

   class MessageStream {
   private:
      friend client;
      friend server;
      MessageStream(msg_size_t capacity = static_cast<msg_size_t>(128));
      MessageStream(uint8_t* buffer, size_t capacity)
            : buffer_{buffer}, capacity_{capacity}, is_dynamic_{false} {}
      ~MessageStream();

   public:
      /**
       * @brief Allocate `size` bytes into the internal holding buffer,
       * returning a pointer to the allocated memory.
       *
       * @param size Number of bytes to allocate
       * @return uint8_t* The start of the allocated buffer.
       */
      uint8_t* allocate(size_t size, size_t align = 1);

      /**
       * @brief Return the pointer to the buffer before seeking `size`
       * bytes forward in the buffer.
       *
       * @param size Number of bytes to seek
       * @return uint8_t* Pointer to the buffer before seeking
       */
      uint8_t* seek(size_t size);

      auto data() { return buffer_; }
      auto size() const { return size_; }

   private:
      uint8_t* buffer_;
      size_t size_;
      size_t capacity_;
      bool is_dynamic_;
   };

   template <typename T>
   constexpr msg_size_t pack_size() {
      return static_cast<msg_size_t>(sizeof(T));
   }

   template <typename T>
   void pack(MessageStream& stream, T value) {
      constexpr auto sz = pack_size<T>();
      static_assert(sz != msg_size_t::dynamic_size, "Cannot default-pack dynamic size types");
      auto* buf = stream.allocate(static_cast<size_t>(sz));
      *buf = value;
   }

   template <typename T>
   T unpack(MessageStream& stream) {
      constexpr auto sz = pack_size<T>();
      static_assert(sz != msg_size_t::dynamic_size, "Cannot default-unpack dynamic size types");
      auto* buf = stream.seek(static_cast<size_t>(sz));
      return *reinterpret_cast<T*>(buf);
   }
} // namespace user::rpc
