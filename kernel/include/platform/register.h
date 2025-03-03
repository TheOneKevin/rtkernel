#pragma once

#include <cxx/utility.h>
#include <stdint.h>

#if !defined(LOADER) || !defined(USERSPACE)
#include "core/constants.h"
#endif

namespace platform::regs {
#ifdef LOADER
   constexpr uint64_t MmioBaseAddress = 0xfe000000;
#elifdef USERSPACE
   constexpr uint64_t MmioBaseAddress = 0xfe000000;
#else
   constexpr uint64_t MmioBaseAddress = 0xfe000000 + core::KernelOffset;
#endif

   /**
    * @brief
    * An empty structure that represents an entire register for read/write.
    * A register must be 4 bytes, castable to T, located at Base + Offset.
    *
    * @tparam Base   The base address of the register.
    * @tparam Offset The offset of the register.
    * @tparam T      The type to cast the register to.
    */
   template <uint64_t Base, uint64_t Offset, typename T>
   struct Register {
      static constexpr auto Address = Base + Offset + MmioBaseAddress;
      static_assert(sizeof(T) == 4, "Register types must always be 4 bytes in size");

      /**
       * @brief Replace the entire register with the given value.
       *
       * @param other The value to replace the register contents with.
       */
      void replace(T other) const ALWAYS_INLINE {
         // 1. Grab a pointer to the replacement value on-stack, and pretend
         //    it's actually a pointer to uint32_t via type punning
         auto punned_value = *reinterpret_cast<uint32_t*>(&other);
         // 2. Grab a pointer to the MMIO register
         auto& reg_ptr = *reinterpret_cast<uint32_t volatile*>(Address);
         // 3. Set the register value
         reg_ptr = punned_value;
      }

      /**
       * @brief Used like &Reg to grab a pointer to the register. Note the return type.
       *
       * @return T volatile*
       */
      auto operator&() const ALWAYS_INLINE { return reinterpret_cast<T volatile*>(Address); }

      /**
       * @brief Used like Reg->Field to address a certain field of the register.
       *
       * @return T volatile*
       */
      auto operator->() const ALWAYS_INLINE { return reinterpret_cast<T volatile*>(Address); }

      /**
       * @return uint32_t The 32-bit register data
       */
      auto val() const ALWAYS_INLINE { return *reinterpret_cast<uint32_t volatile*>(Address); }
   };

}; // namespace platform::regs
