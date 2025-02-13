#pragma once

#include <cxx/linked_list.h>
#include <stdint.h>

namespace loader {

   /// @brief Structure for a range of 64-bit addresses
   using Range = cxx::pair<uint64_t>;

   /// @brief Maximum size for LoaderData::init_image
   constexpr size_t MaxInitImageNameLength = 64;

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
      /// @brief Logging type mask for the kernel. See `LL` in `libkernel/print.h`
      uint8_t kernel_log_mask;
      /// @brief Container to store the user init path
      char init_image[MaxInitImageNameLength];
   };

} // namespace loader
