#pragma once

#include <experimental/coroutine>

#include "train.h"

/**
 * @brief Awaitable to suspend a coroutine until the CO_RESUME command is
 * issued, and the master intercepts it.
 */
struct Train::SequenceAwaitable {
   SequenceAwaitable(Train &);
   constexpr bool await_ready() const noexcept { return false; }
   void await_suspend(std::coroutine_handle<> h) { (void)h; }
   constexpr void await_resume() const noexcept {}
};

/**
 * @brief Return type for the train's coroutines.
 */
struct Train::CoroReturn {
   struct promise_type {
      CoroReturn get_return_object() { return {}; }
      std::suspend_never initial_suspend() { return {}; }
      std::suspend_never final_suspend() noexcept { return {}; }
      void unhandled_exception() {}
      void return_void() {}
   };
};
