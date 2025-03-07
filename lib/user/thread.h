#pragma once

#include <user/syscalls.h>

namespace user::thread {

   /**
    * @brief
    *
    * @param priority
    * @param thread_name
    * @return int
    */
   [[nodiscard]]
   tid_t create(int priority, const char* thread_name);

   /**
    * @brief
    *
    * @return auto
    */
   [[noreturn]]
   static inline auto exit() noexcept {
      user::syscalls::Exit();
   }

   /**
    * @brief
    *
    * @return auto
    */
   static inline auto yield() noexcept { user::syscalls::Yield(); }

   /**
    * @brief Get the task ID of the current thread. This is faster than issuing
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
    * @brief Get the task ID of the parent thread. This is faster than issuing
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
