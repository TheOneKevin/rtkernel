#pragma once

#include <cxx/linked_list.h>
#include <stdint.h>

#include "core/pmm.h"

namespace loader {
   using core::pmm::PageList;

   /// @brief Structure for a range of 64-bit addresses
   using Range = cxx::pair<uint64_t>;

   /// @brief Data the loader hands off to the kernel
   struct LoaderData final {
      static constexpr uint64_t MAGIC_VALUE = 0xDEADBEEF'CAFEBABEULL;
      /// @brief Range of physical addresses for the loader binary only
      Range loader_range;
      /// @brief Range of physical addresses for INITRD
      Range initrd_range;
      /// @brief Range of physical addresses for PFN DB
      Range pfndb_range;
      /// @brief Magic value to test the integrity of the structure
      uint64_t magic;
      /// @brief Physical address of a single page filled with zeroes
      uint64_t zero_page_addr;
   };

   /// @brief Device address range (physical)
   constexpr Range DeviceRange(0xfe00'7000ULL, 0xfec00'000ULL);

   /// @brief Kernel offset, right now just put at the HI memory start
   constexpr auto KernelOffset = 0xffff'0000'00000000ULL;

   /// @brief Kernel image start address, should be kept in sync with the 
   /// `linker.ld` description as well.
   constexpr auto KernelStart = 0xffff'8000'00000000ULL;
} // namespace loader
