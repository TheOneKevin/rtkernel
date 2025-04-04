#include "corolib.h"

#include <cxxabi.h>
#include <elf/elf.h>
#include <user/print.h>
#include <user/private/stacktrace.h>
#include <user/thread.h>

#include <experimental/coroutine>

#include "marklin.h"

DECLARE_STRING_TABLE(TrainEvent, co_func_names, TRAIN_EVENT_LIST_MACRO);

static std::string get_exception_text(std::exception_ptr& eptr) {
   if (!eptr) {
      throw std::bad_exception();
   }
   try {
      std::rethrow_exception(eptr);
   } catch (const std::exception& e) {
      return e.what();
   } catch (const std::string& e) {
      return e;
   } catch (const char* e) {
      return e;
   } catch (...) {
      return "unknown exception";
   }
}

void TrainTask::promise_type::unhandled_exception() {
   error = std::current_exception();
   user::log("%s\r\n", get_exception_text(error.value()).c_str());
   user::thread::print_stack_trace();
}

void EventAwaitable::await_suspend(std::coroutine_handle<TrainTask::promise_type> h) {
   handle_ = h;
   uintptr_t key = (uintptr_t)h.address();
   auto it = reg_.tasks_.find(key);
   if (it == reg_.tasks_.end()) return;
   if (is_log_enabled(LogType::Coroutines)) {
      user::log("Suspended [%p] on event %s\r\n", h.address(),
                TrainEvent_to_string(event_, "UNKNOWN"));
   }
   reg_.tasks_[key].event_ = event_;
}

void TaskRegistry::notify(TrainEvent event_id, TrainTask::promise_type::data_type data) {
   for (auto& [_, task] : tasks_) {
      if (task.event_ != event_id) continue;
      std::coroutine_handle<> h{task};
      if (is_log_enabled(LogType::Coroutines)) {
         user::log("Resuming [%p] by event %s\r\n", h.address(),
                   TrainEvent_to_string(event_id, "UNKNOWN"));
      }
      task.set_data(data);
      task.event_ = std::nullopt;
      h.resume();
   }
}

void TaskRegistry::gc() {
   std::erase_if(tasks_, [this](const auto& item) {
      auto const& [_, t] = item;
      std::coroutine_handle<> handle{t};
      bool destroy = false;
      if (t.promise().error.has_value()) {
         auto eptr = t.promise().error.value();
         user::log("Exception in coroutine [%p] caught: %s\r\n", handle.address(),
                   get_exception_text(eptr).c_str());
         destroy = true;
      } else if (handle.done()) {
         destroy = true;
      }
      if (destroy) {
         if (is_log_enabled(LogType::Coroutines)) {
            user::log("Destroying coroutine [%p]\r\n", handle.address());
         }
         handle.destroy();
      }
      return destroy;
   });
}

void TaskRegistry::add(TrainTask task) {
   std::coroutine_handle<> handle{task};
   if (is_log_enabled(LogType::Coroutines)) {
      user::log("Created coroutine [%p]\r\n", handle.address());
   }
   tasks_[(uintptr_t)handle.address()] = task;
   handle.resume();
   gc();
}
