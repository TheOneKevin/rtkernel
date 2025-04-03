#include "user/rpc.h"

#include <mimalloc.h>

#include <new>
#include <stdexcept>

using namespace user::rpc;
using user::internal::_server_impl;

//===----------------------------------------------------------------------===//
// MessageStream implementation
//===----------------------------------------------------------------------===//

MessageStream::MessageStream(msg_size_t capacity)
      : own_buf_{true}, loc_{0}, size_{0}, resizable_{true} {
   if (capacity == msg_size_t::dynamic_size) {
      throw std::invalid_argument{"Cannot construct a dynamic size MessageStream"};
   } else if (capacity == msg_size_t{0}) {
      capacity_ = 0;
      buffer_ = nullptr;
   } else {
      const auto c = size_t(capacity);
      buffer_ = reinterpret_cast<uint8_t*>(mi_mallocn(c, 1));
      if (buffer_ == nullptr) {
         throw std::bad_alloc{};
      }
      cxx::memset(buffer_, 0, c);
      capacity_ = c;
   }
}

MessageStream::MessageStream(MessageStream&& other) noexcept
      : buffer_{other.buffer_},
        loc_{other.loc_},
        size_{other.size_},
        capacity_{other.capacity_},
        own_buf_{other.own_buf_},
        resizable_{other.resizable_} {
   other.buffer_ = nullptr;
   other.loc_ = 0;
   other.size_ = 0;
   other.capacity_ = 0;
}

MessageStream& MessageStream::operator=(MessageStream&& other) noexcept {
   if (this != &other) {
      // Free current resources
      if (own_buf_) mi_free(buffer_);

      // Transfer ownership
      buffer_ = other.buffer_;
      own_buf_ = other.own_buf_;
      capacity_ = other.capacity_;
      loc_ = other.loc_;
      size_ = other.size_;
      resizable_ = other.resizable_;

      other.buffer_ = nullptr;
      other.loc_ = 0;
      other.size_ = 0;
      other.capacity_ = 0;
   }
   return *this;
}

MessageStream::~MessageStream() {
   // Free the buffer if we allocated it
   if (own_buf_) mi_free(buffer_);
}

uint8_t* MessageStream::allocate(size_t size) {
   const auto old_loc = loc_;
   loc_ = loc_ + size;
   resize(loc_);
   return &buffer_[old_loc];
}

uint8_t* MessageStream::read(size_t size) {
   const auto new_loc = loc_ + size;
   if (new_loc > capacity_) {
      throw std::out_of_range{"Read past the end of buffer"};
   }
   const auto old_loc = loc_;
   loc_ = new_loc;
   return &buffer_[old_loc];
}

void MessageStream::seek_to(size_t place) {
   if (place > size_) {
      throw std::invalid_argument{"Seek past the end of buffer"};
   }
   loc_ = place;
}

void MessageStream::resize(size_t new_size) {
   if (new_size <= capacity_) {
      size_ = new_size;
      return;
   }
   if (!resizable_) {
      throw std::length_error{"Cannot resize this buffer"};
   }
   if (buffer_ == nullptr) {
      buffer_ = reinterpret_cast<uint8_t*>(mi_mallocn(new_size, 1));
   } else {
      buffer_ = reinterpret_cast<uint8_t*>(mi_realloc(buffer_, new_size));
   }
   if (buffer_ == nullptr) {
      throw std::bad_alloc{};
   }
   size_ = new_size;
   capacity_ = new_size;
}

//===----------------------------------------------------------------------===//
// RPC helper functions
//===----------------------------------------------------------------------===//

_server_impl& user::rpc::server() {
   static _server_impl global_server{};
   return global_server;
}

void user::rpc::reply_error(tid_t tid) {
   using namespace user::internal;
   MessageStream reply{pack_size<error_type_t>()};
   reply.resize(0);
   reply.seek_to(0);
   pack<error_type_t>(reply, error_type_t{1});
   // Ignore syscall errors
   (void) user::syscalls::Reply(tid, reply.data(), reply.size());
}
