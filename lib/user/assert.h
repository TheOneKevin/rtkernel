#pragma once

#include <cxx/source_location.h>
#include <user/print.h>
#include <user/thread.h>

namespace {

[[maybe_unused]]
static void assert(bool condition,
                   std::source_location const& loc = std::source_location::current()) {
   if (!condition) [[unlikely]] {
      user::print(
            "Assert failed at %s:%d\r\n"
            "              in \"%s\"\r\n"
            "              TID %lld\r\n",
            loc.file_name(), loc.line(), loc.function_name(), user::thread::get_tid());
      user::thread::exit();
   }
}

[[maybe_unused]]
static void assert(bool condition, const char* message,
                   std::source_location const& loc = std::source_location::current()) {
   if (!condition) [[unlikely]] {
      user::print(
            "Assert failed at %s:%d\r\n"
            "              in \"%s\"\r\n"
            "              TID %lld\r\n"
            "Reason: %s\r\n",
            loc.file_name(), loc.line(), loc.function_name(), user::thread::get_tid(), message);
      user::thread::exit();
   }
}

}
