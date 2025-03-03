#pragma once

#include <stddef.h>

#ifdef USERSPACE
#include <new>
#endif

// Placement-new operator
void* operator new(size_t, void*) throw();

namespace cxx {

   template <typename T>
   struct Allocator {
      using value_type = T;
      using pointer = T*;
      using size_type = size_t;

      pointer allocate(size_type n) {
#ifdef USERSPACE
         void* buf = ::operator new(n * sizeof(T), (std::align_val_t)alignof(T));
         return static_cast<pointer>(buf);
#else
         (void) n;
         return nullptr;
#endif
      }
      void deallocate(pointer ptr, size_type) { ::operator delete(ptr); }
   };

} // namespace cxx
