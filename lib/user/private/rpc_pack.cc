#include "user/private/rpc_pack.h"

#include <cxx/string.h>
#include <mimalloc/mimalloc.h>
#include <user/print.h>

using namespace user::rpc;

MessageStream::MessageStream(msg_size_t capacity) : is_dynamic_{true} {
   assert(capacity != msg_size_t::dynamic_size, "Cannot construct a dynamic size MessageStream");
   const auto c = static_cast<size_t>(capacity);
   buffer_ = reinterpret_cast<uint8_t*>(mi_mallocn(c, sizeof(uint8_t)));
   cxx::memset(buffer_, 0, c);
   size_ = 0;
   capacity_ = c;
}

MessageStream::~MessageStream() {
   // Free the buffer if we allocated it
   if (is_dynamic_) mi_free(buffer_);
}

uint8_t* MessageStream::allocate(size_t size, size_t align) {
   (void)align;
   const auto aligned_size = size_;
   const auto new_size = size + aligned_size;
   if (new_size >= capacity_) [[unlikely]] {
      auto new_capacity = capacity_ + 256;
      buffer_ = reinterpret_cast<uint8_t*>(mi_realloc(buffer_, new_capacity));
      capacity_ = new_capacity;
   }
   auto ptr = &buffer_[aligned_size];
   size_ = new_size;
   return ptr;
}

uint8_t* MessageStream::seek(size_t size) {
   // FIXME(kevin): Should we make this safer by wrapping it?
   if (size_ >= capacity_) return nullptr;
   const auto new_size = size_ + size;
   const auto old_size = size_;
   size_ = new_size;
   return &buffer_[old_size];
}
