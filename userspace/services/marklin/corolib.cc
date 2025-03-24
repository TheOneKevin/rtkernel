#include "corolib.h"

#include <cxxabi.h>
#include <elf/elf.h>
#include <user/print.h>
#include <user/private/stacktrace.h>
#include <user/thread.h>

DECLARE_STRING_TABLE(TrainEvent, co_func_names, TRAIN_EVENT_LIST_MACRO);

void TrainTask::promise_type::unhandled_exception() {
   error = std::current_exception();
   user::thread::print_stack_trace();
}

void EventAwaitable::await_suspend(std::coroutine_handle<> h) {
   user::log("Suspended coroutine %p by event %s\r\n", h.address(),
             TrainEvent_to_string(event_, "UNKNOWN"));
   reg_.coros_[(int)event_].push_back(h);
}

void EventRegistry::notify(TrainEvent event_id) {
   for (auto& handle : coros_[(int)event_id]) {
      user::log("Resuming coroutine %p by event %s\r\n", handle.address(),
             TrainEvent_to_string(event_id, "UNKNOWN"));
      handle.resume();
   }
   coros_[(int)event_id].clear();
}
