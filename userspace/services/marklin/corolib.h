#pragma once

#include <cxx/utility.h>

#include <exception>
#include <experimental/coroutine>
#include <optional>
#include <unordered_map>

#include "cxx/utility.h"

#define TRAIN_EVENT_LIST_MACRO(F) \
   F(CORO_COMMAND)                \
   F(USER_NEW_SEQUENCE)           \
   F(GET_LEADER_STATUS)           \
   F(WAIT_LEADER_RESUME)
DECLARE_ENUM(TrainEvent, TRAIN_EVENT_LIST_MACRO, uint8_t)

struct TrainTask;
struct TaskRegistry;
struct EventAwaitable;

/**
 * @brief Return type for the train's coroutines.
 */
struct TrainTask {
   TrainTask() = default;
   struct promise_type {
      using data_type = bool;

      TrainTask get_return_object() {
         return TrainTask{std::coroutine_handle<promise_type>::from_promise(*this)};
      }
      std::suspend_always initial_suspend() noexcept { return {}; }
      std::suspend_always final_suspend() noexcept { return {}; }
      void unhandled_exception();
      void return_void() {}

   private:
      friend struct TrainTask;
      friend class EventAwaitable;
      friend struct TaskRegistry;
      std::optional<std::exception_ptr> error = std::nullopt;
      data_type promise_data{};
   };

   promise_type const& promise() const { return handle_.promise(); }
   operator std::coroutine_handle<promise_type>() const { return handle_; }
   operator std::coroutine_handle<>() const { return handle_; }
   void set_data(promise_type::data_type data) { handle_.promise().promise_data = data; }

private:
   friend class TaskRegistry;
   friend class EventAwaitable;
   friend struct promise_type;
   TrainTask(std::coroutine_handle<promise_type> h) : handle_{h}, event_{std::nullopt} {}
   std::coroutine_handle<promise_type> handle_;
   std::optional<TrainEvent> event_;
};

struct EventAwaitable {
   constexpr bool await_ready() const noexcept { return false; }
   void await_suspend(std::coroutine_handle<TrainTask::promise_type> h);
   auto await_resume() const noexcept { return handle_.promise().promise_data; }

private:
   friend struct TaskRegistry;
   EventAwaitable(TaskRegistry& reg, TrainEvent id) : ready_{false}, reg_{reg}, event_{id} {}
   const bool ready_;
   TaskRegistry& reg_;
   TrainEvent event_;
   std::coroutine_handle<TrainTask::promise_type> handle_;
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
   void notify(TrainEvent event_id, TrainTask::promise_type::data_type = {});
   void add(TrainTask);

private:
   void gc();
   friend class EventAwaitable;
   std::unordered_map<uintptr_t, TrainTask> tasks_;
};
