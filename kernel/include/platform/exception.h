#pragma once

#include <stdint.h>

#include "cxx/util.h"

namespace platform::exception {

   struct PACKED ExceptionFrame {
      uint64_t x[30];         // x0-x29
      uint64_t link_register; // x30
      uint64_t ret_addr;      // ELR_ELX
      uint64_t pstate;        // SPSR_ELX
      uint64_t stack_ptr;     // SP_ELX
   };

   void init();

} // namespace platform::exception
