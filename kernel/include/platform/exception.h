#pragma once

#include <cxx/util.h>
#include <libkernel/status.h>
#include <stdint.h>

#include "user/syscalls.h"

namespace platform::exception {

   /**
    * @brief Special type to encapsulate the 24-bit interrupt ID.
    */
   enum class int_id_t: uint32_t {};

   /**
    * @brief ...
    */
   struct PACKED Frame {
      uint64_t x[30];    // x0-x29
      uint64_t lr;       // x30
      uint64_t sp_elx;   // SP_ELX
      uint64_t elr_elx;  // ELR_ELX
      uint64_t spsr_elx; // SPSR_ELX
   };

   /**
    * @brief ...
    */
   void init();

   /**
    * @brief Get the 24-bit interrupt ID given the kernel event. If the event
    * is invalid, then returns E::INVALID. Otherwise, returns the ID.
    */
   Result<int_id_t> get_int_id_for(user::syscalls::Event event);

   /**
    * @brief Enables listening to the interrupt given the 24-bit interrupt ID.
    * If the ID is not an IRQ-related event, then this does nothing.
    */
   void install_irq(int_id_t int_id);

} // namespace platform::exception
