#pragma once

namespace platform {

   /**
    * @brief
    * Called by the kernel main function to initialize the platform-sepecific
    * features, such as GPIO, UART, timers and interrupts.
    */
   void init();

   /**
    * @brief
    * Mask all interrupts in the current core.
    */
   static inline void disable_interrupts() { asm volatile("wfe"); }

} // namespace platform
