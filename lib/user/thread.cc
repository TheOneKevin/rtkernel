#include "user/thread.h"

#include <cxx/string.h>
#include <tar/tar.h>

#include <stdexcept>

#include "core/constants.h"
#include "user/rpc.h"
#include "user/syscalls.h"

using user::internal::ThreadInitArgsPacket;
static ThreadInitArgsPacket buffer_{};
static user::rpc::client client_{tid_t::INVALID};

void user::internal::_get_thread_args(ThreadInitArgsPacket pkt) {
   auto const* ptr = reinterpret_cast<char*>(pkt.data());
   const auto sz = pkt.size();
   auto const* end = ptr + sz;
   auto const* current = ptr;

   // Parse thread name (first null-terminated string)
   if (current < end && *current) {
      args_.emplace_back(current);
      current += args_[0].length() + 1; // Skip past null terminator
   }

   // Parse arguments (until we hit double null)
   while (current < end && *current) {
      args_.emplace_back(current);
      current += args_.back().length() + 1; // Skip past null terminator
   }

   // Skip the double null separator
   if (current < end) {
      current++;
   }

   // Parse environment variables
   while (current < end && *current) {
      std::string key{current};
      current += key.length() + 1; // Skip past null terminator
      std::string value;
      if (current < end) {
         value = current;
         current += value.length() + 1; // Skip past null terminator
      } else {
         break;
      }
      environ_[key] = value;
   }
}

user::thread::args::args() : args_{}, env_{} {
   for (auto& [key, value] : user::internal::environ_) env_[key] = value;
}

ThreadInitArgsPacket user::thread::args::buffer(std::string_view thread_name) {
   buffer_.resize(0);
   buffer_.append(thread_name.data(), thread_name.length());
   buffer_.append(0);
   for (auto& name : args_) {
      buffer_.append(name.c_str(), name.length());
      buffer_.append(0);
   }
   buffer_.append(0);
   for (auto& [key, value] : env_) {
      buffer_.append(key.c_str(), key.length());
      buffer_.append(0);
      buffer_.append(value.c_str(), value.length());
      buffer_.append(0);
   }
   return buffer_;
}

tid_t user::thread::create(int priority, std::string_view thread_name) {
   static thread::args default_args{};
   return create(priority, thread_name, default_args);
}

tid_t user::thread::create(int priority, std::string_view thread_name, thread::args& opts) {
   void const* image = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!thread_name.compare(file.header->name)) {
         image = file.header;
         break;
      }
   }
   if (!image) {
      throw std::invalid_argument{"Cannot find the thread image"};
   }
   auto tid = user::syscalls::Create(priority, reinterpret_cast<uint64_t>(image));
   if (tid < 0) {
      throw std::invalid_argument{"Create() syscall failed"};
   }
   auto ret = static_cast<tid_t>(tid);
   client_.set_tid(ret);
   opts.buffer(thread_name);
   client_.invoke<internal::_get_thread_args>(buffer_);
   return ret;
}

void user::internal::_signal_thread_exit(int err) {
   (void) err;
}

void user::thread::wait_for(tid_t child) {
   // FIXME(kevin): This logic is helplessly broken
   user::rpc::server().listen_once();
}

void user::thread::exit(int ec) noexcept {
   if (ec != 0) {
      user::log("Exiting with error code %d\r\n", ec);
   }
   try {
      user::rpc::client{get_parent_tid()}.invoke<user::internal::_signal_thread_exit>(ec);
   } catch (...) {
   }
   syscalls::Exit();
}
