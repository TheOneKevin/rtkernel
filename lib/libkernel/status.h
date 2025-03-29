#pragma once

#include <cxx/utility.h>

#ifndef USERSPACE
#include <libkernel/assert.h>
#define assert1 assert
#else
#include <cassert>
#include <stdexcept>
#define assert1(x, y) assert(x && y)
#define panic(x, y) assert(false && x)
#endif

/**
 * @brief
 * These error codes are used by the kernel to indicate the status of an
 * operation. They are used here instead of exceptions, as C++ exceptions
 * are not supported in the kernel itself.
 */
enum class E {
   // No error
   OK = 0,
   // Function returns, but did no work
   NO_OPERATION,
   // Generic error code
   INVALID,
   // The requested operation is not implemented.
   NOT_IMPLEMENTED,
   // The caller passed an invalid argument to the function.
   INVALID_ARGUMENT,
   // Kernel ran out of free pages to allocate
   OUT_OF_MEMORY,
};

/**
 * @brief
 * For kernel-mode code only.
 * Wrapper around a result that is a checked type. For example, if a function
 * may return type T, but also fail with a result code, you would use this.
 *
 * Example usage:
 * ```cpp
 * Result<int> my_function() {
 *    if(some_condition_failed) return E::MY_ERROR_CODE;
 *    return 100;
 * }
 * ```
 * In order to grab the value out of the Result<T> object, you must check
 * the status. Either use the `status()` method, or rely on the implicit
 * conversion to a bool.
 * ```
 * auto result = my_function();
 * if(!result) error_action;
 * auto value = result.unwrap();
 * ...
 * ```
 * If you attempt to `unwrap()` result without checking it, the object will
 * cause a kernel panic.
 *
 * @tparam T The type to wrap around
 */
template <typename T>
struct Result {
public:
   Result(T&& v) : value_{cxx::move(v)}, error_{E::OK}, armed_{true} {}

   /* implicit */ Result(E e) : unused_{0}, error_{e}, armed_{true} {
      // Do not accept an OK implicit conversion, as that is invalid. But
      // I don't know how to design a template for that, so fail runtime.
      assert1(e != E::OK, "Result<T> where T is not void cannot implicitly convert E::OK.");
   }

   ~Result() {
      if (error_ == E::OK) value_.~T();
   }

   operator bool() { return this->status() == E::OK; }

   E status() {
      armed_ = false;
      return error_;
   }

   T unwrap(std::source_location const& loc = std::source_location::current()) {
      if (armed_ == true) [[unlikely]]
         panic("Attempted to unwrap an armed Result", loc);
      if (error_ != E::OK) [[unlikely]]
         panic("Attempted to unwrap an error Result", loc);
      // Set these to avoid double unwrapping Result
      error_ = E::INVALID;
      armed_ = true;
      // Let go of our ownership of the value
      return cxx::move(value_);
   }

private:
   union {
      char unused_;
      T value_;
   };
   E error_;
   bool armed_;
};

// Specialization Result for void type.
template <>
struct Result<void> {
public:
   /* implicit */
   Result(E e, std::source_location const& loc = std::source_location::current())
         : error_{e}, armed_{true}, loc_{loc} {}
   Result(std::source_location const& loc = std::source_location::current())
         : error_{E::OK}, armed_{false}, loc_{loc} {}
   DELETE_COPY(Result);
   Result(Result&& other, std::source_location const& loc = std::source_location::current())
         : error_(other.error_), armed_(other.armed_), loc_{loc} {
      other.armed_ = false;
   }
   Result& operator=(Result&& other) {
      if (this != &other) {
         error_ = other.error_;
         armed_ = other.armed_;
         // Remain the location where *this* constructed
         other.armed_ = false;
      }
      return *this;
   }
   operator bool() { return this->status() == E::OK; }
   E status() {
      armed_ = false;
      return error_;
   }
   ~Result() {
      if (armed_ == true) [[unlikely]] {
         panic("Attempted to destroy an armed Result constructed here", loc_);
      }
   }

private:
   E error_;
   bool armed_;
   std::source_location loc_;
};

#ifdef USERSPACE
#undef panic
#endif
#undef assert1
