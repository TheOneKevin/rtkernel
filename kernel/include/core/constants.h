#pragma once

#include <cxx/units.h>
#include <cxx/utility.h>
#include <stdint.h>

namespace core {
   /// @brief Structure for a range of 64-bit addresses
   using Range = cxx::pair<uint64_t>;

   /// @brief Device pages for the kernel to map because I don't feel
   /// like adding large pages for them right away.
   constexpr uint64_t DevicePages[] = {
         // System timer
         0xfe00'3000,
         // UART0-3
         0xfe20'1000,
         // GICD
         0xff84'1000,
         // GICC
         0xff84'2000,
   };

   constexpr Range DeviceRange{0xfe00'0000ULL, 0xff850'000ULL};

   /// @brief Kernel offset, right now just put at the HI memory start
   constexpr auto KernelOffset = 0xffff'0000'00000000ULL;

   /// @brief Kernel image start address, should be kept in sync with the
   /// `linker.ld` description as well.
   constexpr auto KernelStart = 0xffff'8000'00000000ULL;

   /// @brief Userspace stack virtual address
   constexpr Range UserStackRange{0x0000fffe'8000'0000ULL, 0x0000ffff'0000'0000ULL};

   /// @brief Userspace heap end address
   constexpr Range UserHeapRange{0x00000000'1000'0000ULL, 0x00000000'e000'0000ULL};

   /// @brief Userspace INITRD address
   constexpr uint64_t UserInitrdAddress = 0x0000fffe'0000'0000ULL;

   /// @brief Length of a kernel tick (in uS)
   constexpr uint64_t KernelTickInterval = 100_ms;
} // namespace core
