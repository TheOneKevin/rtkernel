#pragma once

namespace platform {

   /**
    * @brief
    * Called by the kernel main function to initialize the platform-sepecific
    * features, such as GPIO, UART, timers and interrupts.
    */
   void init();

} // namespace platform
