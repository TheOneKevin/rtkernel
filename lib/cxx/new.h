#pragma once

#include <stddef.h>

// Placement-new operator
void* operator new(size_t, void*) throw();

namespace cxx {
   enum class align_val_t : size_t {};
   struct nothrow_t {
      explicit nothrow_t() = default;
   };
   extern const cxx::nothrow_t nothrow;
} // namespace cxx
