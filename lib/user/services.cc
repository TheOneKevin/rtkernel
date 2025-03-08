#include "user/services.h"

#include <cerrno>
#include <stdexcept>
#include <string>

#include "rpc_wrapper/interface.h"
#include "user/private/_IO_FILE.h"
#include "user/rpc.h"
#include "user/syscalls.h"

using namespace user;

static std::unordered_map<std::string, std::unique_ptr<rpc::client>> ns_dir{};

rpc::client& user::services::nameserver() {
   static rpc::client ns_client{tid_t{0}};
   return ns_client;
}

void user::services::register_as(std::string_view name) {
   if (name.size() > TaskName::MaxNameLength) {
      throw std::invalid_argument{"name exceeded maximum length"};
   }
   // Build a TaskName and perform an RPC
   TaskName name_buf{};
   name.copy(name_buf.name, TaskName::MaxNameLength);
   nameserver().invoke<rpc_wrapper::ns::RegisterAs>(name_buf);
}

rpc::client& user::services::who_is(const char* x) {
   // Grab a string_view of the name: We use raw C-strings because our map
   // cannot lookup string_view keys yet...
   std::string_view name{x};
   if (name.size() > TaskName::MaxNameLength) {
      throw std::invalid_argument{"name exceeded maximum length"};
   }
   // Check if we have cached the client, if so, return a borrowed copy
   auto cached = ns_dir.find(x);
   if (cached != ns_dir.end()) {
      return *cached->second.get();
   }
   // Otherwise, build our TaskName and perform an RPC
   TaskName name_buf{};
   name.copy(name_buf.name, TaskName::MaxNameLength);
   auto tid = nameserver().invoke<rpc_wrapper::ns::WhoIs>(name_buf);
   if (tid == tid_t::INVALID) {
      throw std::runtime_error{"WhoIs() RPC call failed, returned invalid TID"};
   }
   ns_dir[x] = std::make_unique<rpc::client>(tid);
   return *ns_dir[x].get();
}

bool user::services::name_exists(const char* x) {
   std::string_view name{x};
   if (name.size() > TaskName::MaxNameLength) {
      throw std::invalid_argument{"name exceeded maximum length"};
   }
   // Check if it exists in the cache, if so, return true
   if (ns_dir.find(x) != ns_dir.end()) {
      return true;
   }
   // Otherwise, perform an RPC
   TaskName name_buf{};
   name.copy(name_buf.name, TaskName::MaxNameLength);
   auto tid = nameserver().invoke<rpc_wrapper::ns::TryGetName>(name_buf);
   return tid != tid_t::INVALID;
}

int user::services::putc(FILE* fp, char c) {
   if (fp == nullptr || fp->client == nullptr) [[unlikely]] {
      errno = EINVAL;
      return EOF;
   }
   // Add the char to the file buffer
   fp->buffer->data()[fp->buffer_ptr++] = c;
   const bool is_full = fp->buffer_ptr == fp->buffer->capacity();
   if (is_full) {
      if (user::services::fflush(fp) != 0) {
         return EOF;
      }
   }
   return 0;
}

int user::services::fflush(FILE* fp) {
   if (fp == nullptr || fp->client == nullptr) [[unlikely]] {
      errno = EINVAL;
      return EOF;
   }
   // Send a Write() RPC call if the buffer has contents
   if (fp->buffer_ptr > 0) {
      // Define the size of the buffer
      fp->buffer->resize(fp->buffer_ptr);
      // Call the RPC
      fp->client->invoke<rpc_wrapper::io::Write>(*fp->buffer);
      // Reset the buffer
      fp->buffer_ptr = 0;
      fp->buffer->resize(fp->buffer_ptr);
   }
   return 0;
}

int user::services::getc(FILE* fp, int timeout) {
   if (fp == nullptr || fp->client == nullptr) [[unlikely]] {
      errno = EINVAL;
      return EOF;
   }
   // Send an unbuffered Read() to grab 1 character
   return (int)fp->client->invoke<rpc_wrapper::io::Read>(timeout);
}
