/**
 * @brief
 * This file defines the system call numbers that the kernel consumes.
 * There should only be constants in this file and nothing else, as this
 * file will be shared between the kernel and user libraries.
 */

#pragma once

#include <cxx/utility.h>
#include <stdint.h>

namespace user::syscalls {

   enum class ID : unsigned {
      THREAD_CREATE = 0,
      THREAD_MY_TID,
      THREAD_MY_PARENT_TID,
      THREAD_YIELD,
      THREAD_EXIT,

      THREAD_SEND,
      THREAD_RECEIVE,
      THREAD_REPLY,

      AWAIT_EVENT,

      // Keep this at the very bottom always
      TOTAL_SYSCALL_COUNT
   };

#define EVENT_LIST_MACRO(F) \
   F(UPDATE_TIME)           \
   F(UART0_CTS)             \
   F(UART0_RX)              \
   F(UART0_TX)              \
   F(UART3_CTS)             \
   F(UART3_RX)              \
   F(UART3_TX)

   DECLARE_ENUM(Event, EVENT_LIST_MACRO, uint32_t);
   DECLARE_STRING_TABLE(Event, event_names, EVENT_LIST_MACRO);

} // namespace user::syscalls

#ifdef USERSPACE

#include "user/private/svc.h"

/**
 * @brief Special opaque non-implicit-convertible type for TID.
 */
enum class tid_t : int64_t { INVALID = -1 };

namespace user::syscalls {

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Create(int priority, uint64_t entry) {
      auto res = internal::svc2<static_cast<uint64_t>(ID::THREAD_CREATE)>(priority, entry);
      return static_cast<int64_t>(res);
   }

   [[maybe_unused]]
   static tid_t MyTid() {
      auto res = internal::svc0<static_cast<uint64_t>(ID::THREAD_MY_TID)>();
      return static_cast<tid_t>(res);
   }

   [[maybe_unused]]
   static tid_t MyParentTid() {
      auto res = internal::svc0<static_cast<uint64_t>(ID::THREAD_MY_PARENT_TID)>();
      return static_cast<tid_t>(res);
   }

   [[maybe_unused]]
   static void Yield() {
      internal::svc0<static_cast<uint64_t>(ID::THREAD_YIELD)>();
      return;
   }

   [[noreturn, maybe_unused]]
   static void Exit() {
      internal::svc0<static_cast<uint64_t>(ID::THREAD_EXIT)>();
      __builtin_unreachable();
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Send(tid_t tid, void const *msg, size_t msglen, void *reply, size_t replylen) {
      const auto a0 = static_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(msg);
      const auto a2 = msglen;
      const auto a3 = reinterpret_cast<uint64_t>(reply);
      const auto a4 = replylen;
      return internal::svc5<static_cast<uint64_t>(ID::THREAD_SEND)>(a0, a1, a2, a3, a4);
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Receive(tid_t *tid, void *msg, size_t msglen) {
      const auto a0 = reinterpret_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(msg);
      const auto a2 = msglen;
      return internal::svc3<static_cast<uint64_t>(ID::THREAD_RECEIVE)>(a0, a1, a2);
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t Reply(tid_t tid, void *reply, size_t replylen) {
      const auto a0 = static_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(reply);
      const auto a2 = replylen;
      return internal::svc3<static_cast<uint64_t>(ID::THREAD_REPLY)>(a0, a1, a2);
   }

   [[maybe_unused]]
   static int64_t AwaitEvent(Event event) {
      const auto a0 = static_cast<uint64_t>(event);
      return internal::svc1<static_cast<uint64_t>(ID::AWAIT_EVENT)>(a0);
   }

} // namespace user::syscalls

#endif
