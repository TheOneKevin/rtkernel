**TODO**:
-  Interrupt handlers - Add exception handling and reporting in platform.cc
   Routine pseudocode:
   ```

   .global cxx_irq_handler
   common_irq_stub:
      // Setup here (i.e., set up C call stack)
      ...
      // Make the call
      bl cxx_irq_handler
      // Teardown (if any)
      popa
      ...
      eret
   ```
   Then in C, we have:
   ```c
   extern "C" void cxx_irq_handler(
      uint32_t vector_table_index,
      regs_t register_state,
      ...
   ) {
      // Do something here
   }
   ```
- Memory management - Add PMM + Slab allocator
- Context switching (collaborate?)