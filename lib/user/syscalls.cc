#include "user/syscalls.h"
#include "core/constants.h"
#include "user/private/svc.h"

using ID = Syscall;

namespace user::syscalls {

   int64_t Create(int priority, uint64_t entry) noexcept {
      auto res = internal::svc2<static_cast<uint64_t>(ID::THREAD_CREATE)>(priority, entry);
      return static_cast<int64_t>(res);
   }

   tid_t MyTid() noexcept {
      auto res = internal::svc0<static_cast<uint64_t>(ID::THREAD_MY_TID)>();
      return static_cast<tid_t>(res);
   }

   tid_t MyParentTid() noexcept {
      auto res = internal::svc0<static_cast<uint64_t>(ID::THREAD_MY_PARENT_TID)>();
      return static_cast<tid_t>(res);
   }

   void Yield() noexcept {
      internal::svc0<static_cast<uint64_t>(ID::THREAD_YIELD)>();
      return;
   }

   void Exit() noexcept {
      internal::svc0<static_cast<uint64_t>(ID::THREAD_EXIT)>();
      __builtin_unreachable();
   }

   int64_t Send(tid_t tid, void const *msg, size_t msglen, void *reply,
                       size_t replylen) noexcept {
      const auto a0 = static_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(msg);
      const auto a2 = msglen;
      const auto a3 = reinterpret_cast<uint64_t>(reply);
      const auto a4 = replylen;
      return internal::svc5<static_cast<uint64_t>(ID::THREAD_SEND)>(a0, a1, a2, a3, a4);
   }

   int64_t Receive(tid_t *tid, void *msg, size_t msglen) noexcept {
      const auto a0 = reinterpret_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(msg);
      const auto a2 = msglen;
      return internal::svc3<static_cast<uint64_t>(ID::THREAD_RECEIVE)>(a0, a1, a2);
   }

   int64_t Reply(tid_t tid, void *reply, size_t replylen) noexcept {
      const auto a0 = static_cast<uint64_t>(tid);
      const auto a1 = reinterpret_cast<uint64_t>(reply);
      const auto a2 = replylen;
      return internal::svc3<static_cast<uint64_t>(ID::THREAD_REPLY)>(a0, a1, a2);
   }

   int64_t AwaitEvent(Event event) noexcept {
      const auto a0 = static_cast<uint64_t>(event);
      return internal::svc1<static_cast<uint64_t>(ID::AWAIT_EVENT)>(a0);
   }

} // namespace user::syscalls