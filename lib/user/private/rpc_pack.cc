#include "user/private/rpc_pack.h"

#include <mimalloc/mimalloc.h>

#include "cxx/string.h"

using namespace user::rpc;

MessageStream::MessageStream(msg_size_t capacity) {
   assert(capacity != msg_size_t::dynamic_size, "Cannot construct a dynamic size MessageStream");
   const auto c = static_cast<size_t>(capacity);
   buffer_ = reinterpret_cast<uint8_t*>(mi_mallocn(c, sizeof(uint8_t)));
   cxx::memset(buffer_, 0, c);
   capacity_ = c;
   size_ = 0;
   is_dynamic_ = true;
}

MessageStream::~MessageStream() {
   // Free the buffer if we allocated it
   if (is_dynamic_) mi_free(buffer_);
}

uint8_t* MessageStream::allocate(size_t size, size_t align) {
   const auto aligned_size = cxx::align_up(size_, align);
   const auto new_size = size + aligned_size;
   if (new_size >= capacity_) {
      auto new_capacity = capacity_ + 256;
      buffer_ = reinterpret_cast<uint8_t*>(mi_realloc(buffer_, new_capacity));
      capacity_ = new_capacity;
   }
   auto ptr = &buffer_[aligned_size];
   size_ = new_size;
   return ptr;
}

uint8_t* MessageStream::seek(size_t size) {
   const auto new_size = size_ + size;
   assert(new_size < capacity_, "Seek past the end of the buffer!");
   const auto old_size = size_;
   size_ = new_size;
   return &buffer_[old_size];
}
