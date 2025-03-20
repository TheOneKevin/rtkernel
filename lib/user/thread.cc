#include "user/thread.h"

#include <cxx/string.h>
#include <cxxabi.h>
#include <tar/tar.h>

#include <stdexcept>

#include "core/constants.h"
#include "elf/elf.h"
#include "user/private/stacktrace.h"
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
   stdio_file_path_ = "";

   // Parse stdio path
   if (current < end && *current) {
      stdio_file_path_ = std::string(current);
      current += stdio_file_path_.length() + 1; // Skip past null terminator
   }
   
   // Parse arguments (until we hit double null)
   while (current < end && *current) {
      args_.emplace_back(current);
      current += args_.back().length() + 1; // Skip past null terminator
   }

   // Skip the second null separator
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
   stdio_path_ = internal::stdio_file_path_;
}

ThreadInitArgsPacket user::thread::args::buffer(std::string_view thread_name) {
   buffer_.resize(0);
   buffer_.append(stdio_path_.data(), stdio_path_.length());
   buffer_.append(0);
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

static tar::File const* get_thread_image(std::string_view thread_name) {
   tar::File const* image = nullptr;
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);
   for (auto& file : tar::Parser{rd}) {
      if (!thread_name.compare(file.header->name)) {
         image = &file;
         break;
      }
   }
   return image;
}

void const* user::thread::get_self_image() {
   auto image = get_thread_image(current_name());
   if(!image) return nullptr;
   return image->file;
}

static bool _walk_stack(user::internal::stackframe* fr, void* data) {
   auto p = (elf::Parser*)data;
   auto sh = p->get_symbol_name(fr->pc);
   static char buffer[256];
   if (!sh) {
      user::log("PC 0x%08lX: (unknown symbol)\r\n", fr->pc);
   } else {
      int status = 0;
      size_t name_length = strlen(sh);
      size_t demangled_length = 0;
      if (name_length > sizeof(buffer) - 1) {
         user::log("PC 0x%08lX: %s (too long to demangle)\r\n", fr->pc, sh);
      } else {
         auto name = __cxxabiv1::__cxa_demangle(sh, buffer, &demangled_length, &status);
         if (!status && demangled_length < sizeof(buffer)) {
            buffer[demangled_length] = 0;
            user::log("PC 0x%08lX: %s\r\n", fr->pc, name);
         } else {
            user::log("PC 0x%08lX: %s (failed to demangle)\r\n", fr->pc, sh);
         }
      }
   }
   return false;
}

void user::thread::print_stack_trace() {
   auto image = get_self_image();
   if (!image) {
      user::log("Stack trace failed to find ELF image.\r\n");
      return;
   }
   auto parser_r = elf::Parser::parse(image);
   if (!parser_r) {
      user::log("Stack trace failed to parse ELF image.\r\n");
      return;
   }
   auto elf_image = parser_r.unwrap();
   user::log("Begin stack trace:\r\n");
   user::internal::walk_stackframe(_walk_stack, &elf_image);
}

tid_t user::thread::create(int priority, std::string_view thread_name) {
   static thread::args default_args{};
   return create(priority, thread_name, default_args);
}

tid_t user::thread::create(int priority, std::string_view thread_name, thread::args& opts) {
   auto image = get_thread_image(thread_name);
   if (!image) {
      throw std::invalid_argument{"Cannot find the thread image"};
   }
   auto tid = user::syscalls::Create(priority, reinterpret_cast<uint64_t>(image->header));
   if (tid < 0) {
      throw std::invalid_argument{"Create() syscall failed"};
   }
   auto ret = static_cast<tid_t>(tid);
   client_.set_tid(ret);
   opts.buffer(thread_name);
   client_.invoke<internal::_get_thread_args>(buffer_);
   return ret;
}

void user::internal::_signal_thread_exit(int err) { (void)err; }

void user::thread::wait_for(tid_t child) {
   // FIXME(kevin): This logic is helplessly broken
   user::rpc::server().listen_once();
}

void user::thread::exit(int ec) noexcept {
   if (ec != 0) {
      user::log("Exiting with error code %d\r\n", ec);
      print_stack_trace();
   }
   try {
      user::rpc::client{get_parent_tid()}.invoke<user::internal::_signal_thread_exit>(ec);
   } catch (...) {
   }
   syscalls::Exit();
}
