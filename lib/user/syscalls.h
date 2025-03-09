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

/**
 * @brief Special opaque non-implicit-convertible type for TID.
 */
enum class tid_t : int64_t { INVALID = -1 };

namespace user::syscalls {

   [[nodiscard("Return value must be checked for errors")]]
   int64_t Create(int priority, uint64_t entry) noexcept;

   [[clang::noinline]]
   tid_t MyTid() noexcept;

   [[clang::noinline]]
   tid_t MyParentTid() noexcept;

   [[clang::noinline]]
   void Yield() noexcept;

   [[noreturn, clang::noinline]]
   void Exit() noexcept;

   [[nodiscard("Return value must be checked for errors"), clang::noinline]]
   int64_t Send(tid_t tid, void const *msg, size_t msglen, void *reply, size_t replylen) noexcept;

   [[nodiscard("Return value must be checked for errors"), clang::noinline]]
   int64_t Receive(tid_t *tid, void *msg, size_t msglen) noexcept;

   [[nodiscard("Return value must be checked for errors"), clang::noinline]]
   int64_t Reply(tid_t tid, void *reply, size_t replylen) noexcept;

   [[clang::noinline]]
   int64_t AwaitEvent(Event event) noexcept;

} // namespace user::syscalls
