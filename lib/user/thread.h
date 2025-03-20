#pragma once

#include <user/syscalls.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "user/private/rpc_pack.h"

namespace user::internal {
   using ThreadInitArgsPacket = rpc::MessageBuffer<256>;
   extern std::vector<std::string> args_;
   extern std::unordered_map<std::string, std::string> environ_;

   /**
    * @brief
    * RPC stub for crt0.cc to listen and for thread.cc to call;
    * This will hand-off (from thread::create() -> entry()) the thread's
    * initial arguments and environment;
    *
    * @return ThreadInitArgsPacket
    */
   void _get_thread_args(ThreadInitArgsPacket);

   /**
    * @brief
    * RPC stub for parent thread to listen for their child exit; listened for
    * by `thread::wait_for()`
    * 
    * @param err The return code.
    */
   void _signal_thread_exit(int err);

   /**
    * @brief Returns the file (path) for this thread's standard I/O
    * 
    * @return const char* The path of this thread's I/O
    */
   extern std::string stdio_file_path_;

} // namespace user::internal

namespace user::thread {

   /**
    * @brief
    * The arguments object that builds the initial arguments we will pass to
    * the child thread upon startup
    */
   class args {
   public:
      args();
      /// @brief Set's the child process's stdio to `path`
      void set_stdio(std::string_view path) { stdio_path_ = path; }
      /// @brief Puts `value` as an argument
      void putarg(const char* value) { args_.emplace_back(value); }
      /// @brief Puts in the environment the key-value pair
      void putenv(const char* key, const char* value) { env_[key] = value; }
      /// @brief Erases `key` from the environment if it exists
      void unputenv(const char* key) {
         if (env_.find(key) != env_.end()) env_.erase(key);
      }
      /// @brief Clears the environment
      void clearenv() { env_.clear(); }
      /// @brief Build the RPC buffer for this payload and thread name
      internal::ThreadInitArgsPacket buffer(std::string_view thread_name);

   private:
      std::vector<std::string> args_;
      std::unordered_map<std::string, std::string> env_;
      std::string_view stdio_path_;
   };

   /**
    * @brief Gets the number of arguments passed to this thread (>= 1)
    */
   static inline auto argc() { return internal::args_.size(); }

   /**
    * @brief Gets the i-th argument passed to this thread
    */
   static inline std::string_view argv(int i) { return internal::args_[i]; }

   /**
    * @brief Gets the current thread's name
    */
   static inline std::string_view current_name() { return argv(0); }

   /**
    * @brief Prints the stack trace of the current thread at the current PC.
    */
   void print_stack_trace();

   /**
    * @brief Waits for the given direct child thread to exit. Behaviour is
    * undefined if the given ID is not a direct child.
    */
   void wait_for(tid_t);

   /**
    * @brief Get the current thread's image. Return pointer is to the start
    * of the file.
    */
   void const* get_self_image();

   /**
    * @brief
    *
    * @param priority
    * @param thread_name
    * @return tid_t
    */
   tid_t create(int priority, std::string_view thread_name);

   /**
    * @brief
    *
    * @param priority
    * @param thread_name
    * @param opts
    * @return tid_t
    */
   tid_t create(int priority, std::string_view thread_name, args& opts);

   /**
    * @brief
    * Exits the current process and signals to parent that we're dead.
    */
   [[noreturn]]
   void exit(int ec = 0) noexcept;

   /// @brief yield() system call wrapper
   static inline void yield() noexcept { user::syscalls::Yield(); }

   /**
    * @brief
    * Get the task ID of the current thread. This is faster than issuing
    * a system call because our thread ID will be cached forever.
    */
   [[maybe_unused]]
   static auto get_tid() noexcept {
      static tid_t tid = tid_t::INVALID;
      if (tid == tid_t::INVALID) [[unlikely]]
         tid = user::syscalls::MyTid();
      return tid;
   }

   /**
    * @brief
    * Get the task ID of the parent thread. This is faster than issuing
    * a system call because the parent ID will be cached forever.
    */
   [[maybe_unused]]
   static auto get_parent_tid() noexcept {
      static tid_t tid = tid_t::INVALID;
      if (tid == tid_t::INVALID) [[unlikely]]
         tid = user::syscalls::MyParentTid();
      return tid;
   }

} // namespace user::thread
