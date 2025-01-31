#pragma once

#include <cxx/linked_list.h>
#include <stdint.h>

#include "core/pmm.h"

namespace loader {
   /// @brief Alias data structure for a list of pages
   using PageList = cxx::IntrusiveList<core::pmm::Page>;

   /// @brief Structure for a range of 64-bit addresses
   struct Range final {
      uint64_t start;
      uint64_t end;
      Range() = default;
      Range(uint64_t start, uint64_t end) : start{start}, end{end} {}
   };

   /// @brief Data the loader hands off to the kernel
   struct LoaderData final {
      Range loader_range;
      Range initrd_range;
      Range pfndb_range;
      PageList kernel_list;
      PageList loader_list;
   };
} // namespace loader
