#pragma once

#include <cxx/utility.h>

#include <array>
#include <exception>
#include <experimental/coroutine>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "cxx/utility.h"

#define TRAIN_EVENT_LIST_MACRO(F) F(CORO_COMMAND) F(USER_NEW_SEQUENCE)
DECLARE_ENUM(TrainEvent, TRAIN_EVENT_LIST_MACRO, uint8_t)

struct TrainTask;
struct TaskRegistry;

struct EventAwaitable {
   constexpr bool await_ready() const noexcept { return false; }
   void await_suspend(std::coroutine_handle<> h);
   // Note, we don't actually return anything here. It would be nice if we could
   // so user_seq_ doesn't have to exit, however that's a bit too complex IMO.
   constexpr void await_resume() const noexcept {}

private:
   friend struct TaskRegistry;
   EventAwaitable(TaskRegistry& r, TrainEvent id) : reg_{r}, event_{id} {}
   TaskRegistry& reg_;
   TrainEvent event_;
};

/**
 * @brief
 * Registry for coroutines to be able to wait for events, and the train to
 * signal an event has happened (and so resume all coroutines).
 */
class TaskRegistry {
public:
   TaskRegistry() = default;
   /**
    * @brief Build the awaitable object, who will then register itself with us
    * when the `await_suspend()` routine is called on it.
    *
    * @param event_id The event to wait for
    * @return EventAwaitable The awaitable object
    */
   EventAwaitable await(TrainEvent event_id) { return {*this, event_id}; }
   void notify(TrainEvent event_id);
   void add(TrainTask);

private:
   void gc();
   friend class EventAwaitable;
   std::unordered_map<uintptr_t, TrainTask> tasks_;
   bool log_coro_;
};

/**
 * @brief Return type for the train's coroutines.
 */
struct TrainTask {
   TrainTask() = default;
   struct promise_type {
      TrainTask get_return_object() {
         return TrainTask{std::coroutine_handle<promise_type>::from_promise(*this)};
      }
      std::suspend_always initial_suspend() noexcept { return {}; }
      std::suspend_always final_suspend() noexcept { return {}; }
      void unhandled_exception();
      void return_void() {}
      std::optional<std::exception_ptr> error = std::nullopt;
   };
   promise_type const& promise() const { return handle_.promise(); }
   operator std::coroutine_handle<promise_type>() const { return handle_; }
   operator std::coroutine_handle<>() const { return handle_; }

private:
   friend class TaskRegistry;
   friend class EventAwaitable;
   friend struct promise_type;
   TrainTask(std::coroutine_handle<promise_type> h) : handle_{h}, event_{std::nullopt} {}
   std::coroutine_handle<promise_type> handle_;
   std::optional<TrainEvent> event_;
};
