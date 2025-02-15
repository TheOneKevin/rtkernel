#pragma once

#include <cxx/util.h>
#include <libkernel/status.h>
#include <stdint.h>

#include "user/syscalls.h"

namespace platform::exception {

   /**
    * @brief Special type to encapsulate the 24-bit interrupt ID.
    * Ref: BCM2711 Arm Peripherals, Figure 7. GIC IRQ routing & Table 102. VC peripheral IRQs
    */
   enum class IrqID : uint32_t { TIMER_C1 = 97, TIMER_C3 = 99 };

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
   void setup_gic();

   /**
    * @brief Get the 24-bit interrupt ID given the kernel event. If the event
    * is invalid, then returns E::INVALID. Otherwise, returns the ID.
    */
   Result<IrqID> get_irq_id_for(user::syscalls::Event event);

   /**
    * @brief Enables listening to the interrupt given the 24-bit interrupt ID.
    * If the ID is not an IRQ-related event, then this does nothing.
    */
   void install_irq(IrqID irq_id);

   /**
    * @brief Handles a generic error when an exception fails. Serves as a
    * fallthrough error handler.
    *
    * @param frame The exception frame.
    * @param kind The exception "kind" code.
    */
   [[noreturn]]
   void handle_error(Frame* frame, uint64_t kind);

} // namespace platform::exception
