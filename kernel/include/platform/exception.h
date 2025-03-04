#pragma once

#include <cxx/utility.h>
#include <libkernel/status.h>
#include <stdint.h>

#include "user/syscalls.h"

namespace platform::exception {

   /**
    * @brief Special type to encapsulate the 24-bit interrupt ID.
    *
    * Ref: BCM2711 Arm Peripherals, Figure 7. GIC IRQ routing & Table 102. VC peripheral IRQs
    */
   enum class IrqID : uint32_t { TIMER_C1 = 97, UART = 153 };

   /**
    * @brief The exception frame structure
    */
   struct PACKED Frame {
      uint64_t x[30];    // x0-x29
      uint64_t lr;       // x30
      uint64_t sp_elx;   // SP_ELX
      uint64_t elr_elx;  // ELR_ELX
      uint64_t spsr_elx; // SPSR_ELX
   };

   void init();
   void setup_gic();

   /**
    * @brief Installs an event to the IRQ handler.
    *
    * This function installs an event to the IRQ handler, allowing the event
    * to be processed when the corresponding IRQ is triggered. The caller does not
    * need to worry about mapping the event to a specific IRQ or handling hardware
    * details. When the IRQ occurs, the IRQ handler will invoke `event::handle`
    * to let the event handler process the event.
    *
    * @param event The event to be installed.
    * @return The IRQ ID that the event is mapped to if succeed.
    */
   Result<IrqID> install_irq(user::syscalls::Event event);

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
