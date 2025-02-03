#pragma once

#include <cxx/util.h>
#include <stdint.h>

namespace platform::exception {

   struct PACKED Frame {
      uint64_t x[30];    // x0-x29
      uint64_t lr;       // x30
      uint64_t sp_elx;   // SP_ELX
      uint64_t elr_elx;  // ELR_ELX
      uint64_t spsr_elx; // SPSR_ELX
   };

   void init();

} // namespace platform::exception
