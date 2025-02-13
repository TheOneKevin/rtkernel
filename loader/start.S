/* ===--------------------------------------------------------------------=== */
// Constants
/* ===--------------------------------------------------------------------=== */

// SCTLR_EL1, System Control Register (EL1)
// Architecture Reference Manual Section D17.2.118
SCTLR_RESERVED = (3 << 28) | (3 << 22) | (1 << 20) | (1 << 11)
SCTLR_WFE_WFI = (1 << 18) | (1 << 16)

// CPTR_EL2, Architectural Feature Trap Register (EL2)
// Architecture Reference Manual Section D17.2.31
FPEN_TRAP = (3 << 20)
ZEN_TRAP = (3 << 16)

// HCR_EL2, Hypervisor Configuration Register (EL2)
// Architecture Reference Manual Section D17.2.48
HCR_RW = (1 << 31)
HCR_E2H = (1 << 34)

// SPSR_EL2, Saved Program Status Register (EL2)
// Architecture Reference Manual Section C5.2.19
SPSR_MASK_ALL = (11 << 6) // mask D,I,F
SPSR_EL1 = (5 << 0) // EL1 with SP_EL1

/* ===--------------------------------------------------------------------=== */
// Section .text.boot
// NOTE: We **must** to keep x0 intact for loader_main and kernel_main
/* ===--------------------------------------------------------------------=== */

.section ".text.boot"
.global _start
_start:
   // If this is not Core 0, exit to wfe-loop
   mrs x1, mpidr_el1
   and x1, x1, #3
   cbnz x1, exit

   // Are we already in EL1?
   mrs x1, CurrentEL
   and x1, x1, #8
   cbz x1, el1_entry

   // Disable EL1 trap on FP/SIMD/SVE instructions
   ldr x2, =(FPEN_TRAP | ZEN_TRAP)
   msr cptr_el2, x2

   // Set execution state for EL1 to AArch64
   // NOTE: This also clears the E2H bit of the register. This puts
   // the processor into "D8.1.2.1 Non-secure EL1&0 translation regime"
   // with Secure EL2 disabled.
   ldr x3, =HCR_RW
   msr hcr_el2, x3

   // Switch to EL1 by fake exception return
   ldr x4, =(SPSR_MASK_ALL | SPSR_EL1)
   msr spsr_el2, x4
   adr x5, el1_entry
   msr elr_el2, x5

   // Jump to el1_entry
   eret

el1_entry:
   // Configure processor
   ldr x1, =(SCTLR_RESERVED | SCTLR_WFE_WFI)
   msr sctlr_el1, x1

   // Disable EL0 trap on FP/SIMD/SVE instructions
   ldr x1, =(FPEN_TRAP | ZEN_TRAP)
   msr cpacr_el1, x1

   // Initialize SP (initial stack below text here)
   ldr x1, =stack_top_
   mov sp, x1
    
   // Branch and link to main routine in C/C++
   bl loader_main

exit:
   wfe
   b exit

.global jump_to_kernel
jump_to_kernel:
   mov sp, x2
   br x1

/* ===--------------------------------------------------------------------=== */
// Section .bootloader_stack
/* ===--------------------------------------------------------------------=== */

.section ".bootloader.stack"
.align 16

stack_bottom_:
   .zero 4096
stack_top_:
