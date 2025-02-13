#pragma once

#include <stddef.h>

namespace cxx {

   enum class align_val_t : size_t {};
   struct nothrow_t {
      explicit nothrow_t() = default;
   };
   extern const cxx::nothrow_t nothrow;

} // namespace cxx

// Placement-new operator
void* operator new(size_t, void*) throw();

// Basic new operators
[[nodiscard]] void* operator new(size_t n) noexcept(false);
[[nodiscard]] void* operator new[](size_t n) noexcept(false);

// Non-throwing new operators
[[nodiscard]] void* operator new(size_t n, const cxx::nothrow_t& tag) noexcept;
[[nodiscard]] void* operator new[](size_t n, const cxx::nothrow_t& tag) noexcept;

// Aligned new operators (C++17, for allocating over-aligned memory)
void* operator new(size_t n, cxx::align_val_t al) noexcept(false);
void* operator new[](size_t n, cxx::align_val_t al) noexcept(false);

// Aligned non-throwing new operators
void* operator new(size_t n, cxx::align_val_t al, const cxx::nothrow_t&) noexcept;
void* operator new[](size_t n, cxx::align_val_t al, const cxx::nothrow_t&) noexcept;

// Basic delete operators
void operator delete(void* p) noexcept;
void operator delete[](void* p) noexcept;

// Delete operators with size parameter (C++14, allows optimization)
void operator delete(void* p, size_t n) noexcept;
void operator delete[](void* p, size_t n) noexcept;

// Non-throwing delete operators
void operator delete(void* p, const cxx::nothrow_t&) noexcept;
void operator delete[](void* p, const cxx::nothrow_t&) noexcept;

// Aligned delete operators (C++17, for over-aligned memory)
void operator delete(void* p, cxx::align_val_t al) noexcept;
void operator delete[](void* p, cxx::align_val_t al) noexcept;
void operator delete(void* p, size_t n, cxx::align_val_t al) noexcept;
void operator delete[](void* p, size_t n, cxx::align_val_t al) noexcept;

// Aligned non-throwing delete operators
void operator delete(void* p, cxx::align_val_t al, const cxx::nothrow_t&) noexcept;
void operator delete[](void* p, cxx::align_val_t al, const cxx::nothrow_t&) noexcept;

namespace cxx {

   template <typename T>
   struct Allocator {
      using value_type = T;
      using pointer = T*;
      using size_type = size_t;

      pointer allocate(size_type n) {
         void* buf = ::operator new(n * sizeof(T), (align_val_t)alignof(T));
         return static_cast<pointer>(buf);
      }
      void deallocate(pointer ptr, size_type) { ::operator delete(ptr); }
   };

} // namespace cxx
