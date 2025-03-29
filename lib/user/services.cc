#include "user/services.h"

#include <cerrno>
#include <memory>
#include <stdexcept>
#include <string>

#include "cxx/linked_list.h"
#include "rpc_wrapper/interface.h"
#include "user/private/_IO_FILE.h"
#include "user/rpc.h"
#include "user/syscalls.h"
#include "user/thread.h"

using namespace user;
using user::services::task_desc;

//===----------------------------------------------------------------------===//

struct FileDesc : cxx::IntrusiveListNode<FileDesc> {
   bool open = false;
   int channel = -1;
   tid_t handler = tid_t::INVALID;
   auto valid() const { return open && channel >= 0 && handler != tid_t::INVALID; }
};

struct NsDirEnt {
   tid_t client;
   int channel;
   NsDirEnt(int ch, tid_t id) : client{id}, channel{ch} {}
   auto pair() const { return std::make_pair(int(channel), tid_t(client)); }
};

struct FileDescAllocator {
private:
   static constexpr int MAX_FDS = 32;
   FileDesc fds_[MAX_FDS];
   cxx::IntrusiveList<FileDesc> free_fds_;

public:
   FileDescAllocator() {
      free_fds_ = cxx::IntrusiveList<FileDesc>{};
      for (int i = 0; i < MAX_FDS; i++) {
         fds_[i] = FileDesc{};
         free_fds_.push_back(&fds_[i]);
      }
      allocate(0);
      allocate(1);
      allocate(2);
   }

   FileDesc* allocate() {
      if (free_fds_.empty()) {
         throw std::runtime_error{"out of file descriptors"};
      }
      auto fd = free_fds_.pop_front();
      fd->open = true;
      return fd;
   }

   FileDesc* allocate(int i) {
      auto ret = &fds_[i];
      if (ret->open) {
         throw std::runtime_error{"cannot allocate an opened file descriptor"};
      }
      free_fds_.remove(ret);
      ret->open = true;
      return ret;
   }

   void free(FileDesc* fd) {
      free_fds_.push_back(fd);
      fd->open = false;
   }

   FileDesc* get(int i) { return &fds_[i]; }

   int get(FileDesc* fd) { return fd - fds_; }
};

FileDescAllocator file_descs{};
static std::unordered_map<tid_t, std::unique_ptr<rpc::client>> client_cache{};
static std::unordered_map<std::string, NsDirEnt> ns_dir{};

static std::reference_wrapper<rpc::client> get_or_add_client(tid_t id) {
   if (client_cache.find(id) == client_cache.end()) {
      client_cache[id] = std::move(std::make_unique<rpc::client>(id));
   }
   return *client_cache.find(id)->second.get();
}

//===----------------------------------------------------------------------===//

void user::services::register_as(std::string_view name, int channel) {
   if (name.size() > TaskName::MaxNameLength) {
      throw std::invalid_argument{"name exceeded maximum length"};
   }
   if (channel < 0) {
      throw std::invalid_argument{"channel cannot be negative"};
   }
   // Build a TaskName and perform an RPC
   TaskName name_buf{};
   name.copy(name_buf.name, TaskName::MaxNameLength);
   nameserver().invoke<rpc_wrapper::ns::RegisterAs>(name_buf, channel);
}

rpc::client& user::services::who_is(const char* name) {
   auto [_, id] = who_is_channel(name);
   return get_or_add_client(id);
}

int user::services::putc(FILE* fp, char c) {
   if (fp == nullptr || fp->client == nullptr) [[unlikely]] {
      errno = EINVAL;
      return EOF;
   }

   // Add the char to the file buffer
   fp->buffer->data()[fp->buffer_ptr++] = c;

   // Determine if we should flush or not (depending on setvbuf type)
   const bool is_full = fp->buffer_ptr == fp->buffer->capacity();
   bool should_flush = is_full;
   if (fp->buffer_type == _IONBF) {
      should_flush = true;
   }
   if (fp->buffer_type == _IOLBF) {
      should_flush |= c == '\n';
   }

   // Flush the buffers if so
   if (should_flush) {
      if (user::services::fflush(fp) != 0) {
         return EOF;
      }
   }
   return 0;
}

int user::services::getc(FILE* fp, us_t timeout) {
   if (fp == nullptr || fp->client == nullptr) [[unlikely]] {
      errno = EINVAL;
      return EOF;
   }
   // Is there data in our ring buffer?
   // If not, send a Read() RPC to grab some input
   if (fp->rx_buffer->empty()) {
      auto data = fp->client->invoke<rpc_wrapper::io::Read>(0, fp->channel, timeout);
      if (data.size() == 0) {
         errno = EIO;
         return EOF;
      }
      // Add it to our ring buffer
      for (size_t i = 0; i < data.size(); i++) {
         fp->rx_buffer->push(data.data()[i]);
      }
   }
   return fp->rx_buffer->pop();
}

tick_t user::services::time() {
   if (thread::get_parent_tid() == tid_t::INVALID) [[unlikely]] {
      return 0_ticks;
   }
   auto& clock_server = who_is("/dev/rtc");
   return clock_server.invoke<rpc_wrapper::clock::Time>();
}

void user::services::delay(tick_t ticks) {
   if (thread::get_parent_tid() == tid_t::INVALID) [[unlikely]] {
      return;
   }
   auto& clock_server = who_is("/dev/rtc");
   clock_server.invoke<rpc_wrapper::clock::Delay>(ticks);
}

void user::services::delay_until(tick_t ticks) {
   if (thread::get_parent_tid() == tid_t::INVALID) [[unlikely]] {
      return;
   }
   auto& clock_server = who_is("/dev/rtc");
   clock_server.invoke<rpc_wrapper::clock::DelayUntil>(ticks);
}

//===----------------------------------------------------------------------===//

rpc::client& user::services::nameserver() {
   static rpc::client ns_client{tid_t{0}};
   return ns_client;
}

task_desc user::services::who_is_channel(const char* x) {
   // Grab a string_view of the name: We use raw C-strings because our map
   // cannot lookup string_view keys yet...
   std::string_view name{x};
   if (name.size() > TaskName::MaxNameLength) {
      throw std::invalid_argument{"name exceeded maximum length"};
   }
   // Check if we have cached the client, if so, return a borrowed copy
   auto cached = ns_dir.find(x);
   if (cached != ns_dir.end()) {
      return cached->second.pair();
   }
   // Otherwise, build our TaskName and perform an RPC
   TaskName name_buf{};
   name.copy(name_buf.name, TaskName::MaxNameLength);
   auto task = nameserver().invoke<rpc_wrapper::ns::WhoIs>(name_buf);
   if (!task.valid()) {
      throw std::runtime_error{"WhoIs() RPC call failed, returned invalid TID"};
   }
   ns_dir.try_emplace(x, std::move(NsDirEnt{task.channel, task.id}));
   cached = ns_dir.find(x);
   return cached->second.pair();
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
   auto task = nameserver().invoke<rpc_wrapper::ns::TryGetName>(name_buf);
   return task.valid();
}

//===----------------------------------------------------------------------===//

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
      fp->buffer->metadata().channel = fp->channel;
      fp->client->invoke<rpc_wrapper::io::Write>(*fp->buffer);
      // Reset the buffer
      fp->buffer_ptr = 0;
      fp->buffer->resize(fp->buffer_ptr);
   }
   return 0;
}

int user::services::open(const char* pathname, int flags, mode_t mode) {
   // See if the file exists in the first place
   if (!name_exists(pathname)) {
      errno = ENOENT;
      return -1;
   }
   // Otherwise, grab the file's handler (if there is one)
   try {
      auto [channel, id] = user::services::who_is_channel(pathname);
      auto fd = file_descs.allocate();
      fd->channel = channel;
      fd->handler = id;
      return file_descs.get(fd);
   } catch (...) {
      errno = ENOENT;
      return -1;
   }
}

FILE* user::services::fdopen(int fd, const char*) {
   using rpc_wrapper::io::TxPacket;
   // Check if the given file descriptor is valid (aka opened)
   auto& fdir = *file_descs.get(fd);
   if (!fdir.valid()) {
      errno = EINVAL;
      return NULL;
   }
   // Try to build the FILE* object using the file desc data
   try {
      auto& client = get_or_add_client(fdir.handler).get();
      auto file = (FILE*)malloc(sizeof(FILE));
      if (file == NULL) {
         errno = ENOMEM;
         return NULL;
      }
      file->buffer = new TxPacket();
      file->rx_buffer = new FILE::RingBufferT();
      file->buffer_ptr = 0;
      file->client = &client;
      file->channel = fdir.channel;
      return file;
   } catch (...) {
      errno = ENOENT;
      return NULL;
   }
}

int user::services::reopen(rpc_wrapper::ns::Task& pts) {
   auto fdir = file_descs.allocate();
   // Populate the slave handler here
   fdir->channel = pts.channel;
   fdir->handler = pts.id;
   return file_descs.get(fdir);
}

int user::services::posix_openpt(int) {
   auto& client = who_is("/dev/ptmx");
   // Call Open() on the PTY master to get the slave task ID
   auto pts = client.invoke<rpc_wrapper::pts::Open>();
   return reopen(pts);
}

std::string user::services::ptsname(int fd) {
   auto fdir = *file_descs.get(fd);
   // Check if the given file descriptor is valid (aka opened)
   if (!fdir.valid()) {
      errno = EINVAL;
      return NULL;
   }
   // Perform RPC call to PTS to grab its name
   auto& client = get_or_add_client(fdir.handler).get();
   auto name = client.invoke<rpc_wrapper::pts::Name>(fdir.channel);
   return std::string{name.name};
}
