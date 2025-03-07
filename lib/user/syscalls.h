/**
 * @brief
 * This file defines the system call numbers that the kernel consumes.
 * There should only be constants in this file and nothing else, as this
 * file will be shared between the kernel and user libraries.
 */

#pragma once

#include <cxx/utility.h>
#include <stdint.h>

#include "core/constants.h"
#include "user/private/svc.h"

/**
 * @brief Special opaque non-implicit-convertible type for TID.
 */
enum class tid_t : int64_t { INVALID = -1 };

namespace user::syscalls {

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Create(int priority, uint64_t entry) noexcept {
      auto res = internal::svc2<static_cast<uint64_t>(Syscall::THREAD_CREATE)>(priority, entry);
      return static_cast<int64_t>(res);
   }

   [[maybe_unused]]
   static tid_t MyTid() noexcept {
      auto res = internal::svc0<static_cast<uint64_t>(Syscall::THREAD_MY_TID)>();
      return static_cast<tid_t>(res);
   }

   [[maybe_unused]]
   static tid_t MyParentTid() noexcept {
      auto res = internal::svc0<static_cast<uint64_t>(Syscall::THREAD_MY_PARENT_TID)>();
      return static_cast<tid_t>(res);
   }

   [[maybe_unused]]
   static void Yield() noexcept {
      internal::svc0<static_cast<uint64_t>(Syscall::THREAD_YIELD)>();
      return;
   }

   [[noreturn, maybe_unused]]
   static void Exit() noexcept {
      internal::svc0<static_cast<uint64_t>(Syscall::THREAD_EXIT)>();
      __builtin_unreachable();
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Send(tid_t tid, void const *msg, size_t msglen, void *reply,
                       size_t replylen) noexcept {
      const auto a0 = static_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(msg);
      const auto a2 = msglen;
      const auto a3 = reinterpret_cast<uint64_t>(reply);
      const auto a4 = replylen;
      return internal::svc5<static_cast<uint64_t>(Syscall::THREAD_SEND)>(a0, a1, a2, a3, a4);
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Receive(tid_t *tid, void *msg, size_t msglen) noexcept {
      const auto a0 = reinterpret_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(msg);
      const auto a2 = msglen;
      return internal::svc3<static_cast<uint64_t>(Syscall::THREAD_RECEIVE)>(a0, a1, a2);
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Reply(tid_t tid, void *reply, size_t replylen) noexcept {
      const auto a0 = static_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(reply);
      const auto a2 = replylen;
      return internal::svc3<static_cast<uint64_t>(Syscall::THREAD_REPLY)>(a0, a1, a2);
   }

   [[maybe_unused]]
   static int64_t AwaitEvent(Event event) noexcept {
      const auto a0 = static_cast<uint64_t>(event);
      return internal::svc1<static_cast<uint64_t>(Syscall::AWAIT_EVENT)>(a0);
   }

} // namespace user::syscalls
