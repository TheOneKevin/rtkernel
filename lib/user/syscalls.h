/**
 * @brief
 * This file defines the system call numbers that the kernel consumes.
 * There should only be constants in this file and nothing else, as this
 * file will be shared between the kernel and user libraries.
 */

#pragma once

#include <stdint.h>

#include "user/private/svc.h"

// FIXME(kevin): I will rename this file to "system.h"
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

   enum class Event : unsigned {
      UPDATE_TIME = 0,

      // Keep this at the very bottom always
      TOTAL_EVENTS_COUNT
   };

   typedef int64_t tid_t;

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static tid_t Create(int priority, uint64_t entry) {
      auto res = internal::svc2<static_cast<uint64_t>(ID::THREAD_CREATE)>(priority, entry);
      return static_cast<tid_t>(res);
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
      const auto a0 = tid;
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
      const auto a0 = tid;
      const auto a1 = reinterpret_cast<uint64_t>(reply);
      const auto a2 = replylen;
      return internal::svc3<static_cast<uint64_t>(ID::THREAD_REPLY)>(a0, a1, a2);
   }

   [[nodiscard("Return value must be checked for errors"), maybe_unused]]
   static int64_t AwaitEvent(int event_id) {
      const auto a0 = event_id;
      return internal::svc1<static_cast<uint64_t>(ID::AWAIT_EVENT)>(a0);
   }

} // namespace user::syscalls
