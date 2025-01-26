.section .text.boot.vector_table
.global vector_table_init

// The offset is the size of all saved registers (except x30 and x31)
// Each register is 8 bytes, so the offset is 30 * 8 = 240 bytes
#define registers_size_offset 0xf0

vector_table_init:
   ldr x0, =vector_table
   msr VBAR_EL1, x0
   isb
   ret


.macro save_registers
   // Save x0 on SP_EL1 to avoid overwriting it
   // Then read SP_EL0 to x0 as the base to save registers on the user stack
   str x0, [sp, #-8]!
   mrs x0, SP_EL0

   // Skip the space for x30, ELR_EL1, SPSR_EL1 and SP_EL0
   sub x0, x0, #32

   // Save all general purpose registers
   stp x28, x29, [x0, #-16]!
   stp x26, x27, [x0, #-16]!
   stp x24, x25, [x0, #-16]!
   stp x22, x23, [x0, #-16]!
   stp x20, x21, [x0, #-16]!
   stp x18, x19, [x0, #-16]!
   stp x16, x17, [x0, #-16]!
   stp x14, x15, [x0, #-16]!
   stp x12, x13, [x0, #-16]!
   stp x10, x11, [x0, #-16]!
   stp x8, x9, [x0, #-16]!
   stp x6, x7, [x0, #-16]!
   stp x4, x5, [x0, #-16]!
   stp x2, x3, [x0, #-16]!
   str x1, [x0, #-8]!
   // Only move the pointer, come back to save x0 later
   sub x0, x0, #8

   // x1-3 have already been saved, now can use them to save system registers
   mrs x1, ELR_EL1
   mrs x2, SPSR_EL1
   mrs x3, SP_EL0
   stp x30, x1, [x0, #registers_size_offset]
   stp x2, x3, [x0, #registers_size_offset+16]

   // Finally read x0 back to x1 and save it
   ldr x1, [sp], #8
   str x1, [x0]

   // Now we have x0 points to the start of the context frame
.endm


// x0 is expected to be the start of the context frame
restore_registers_and_eret:
   // Restore system registers first
   ldp x30, x1, [x0, #registers_size_offset]
   ldp x2, x3, [x0, #registers_size_offset+16]
   msr ELR_EL1, x1
   msr SPSR_EL1, x2
   msr SP_EL0, x3

   // Skip x0, come back to restore it after restoring all other registers
   ldr x1, [x0, #8]!
   ldp x2, x3, [x0], #16
   ldp x4, x5, [x0], #16
   ldp x6, x7, [x0], #16
   ldp x8, x9, [x0], #16
   ldp x10, x11, [x0], #16
   ldp x12, x13, [x0], #16
   ldp x14, x15, [x0], #16
   ldp x16, x17, [x0], #16
   ldp x18, x19, [x0], #16
   ldp x20, x21, [x0], #16
   ldp x22, x23, [x0], #16
   ldp x24, x25, [x0], #16
   ldp x26, x27, [x0], #16
   ldp x28, x29, [x0], #16

   // Now go back to restore x0, and we are done, eret back to the user space
   ldr x0, [x0, #registers_size_offset]
   eret


// x0 == 0: Begin a new thread, should set up the stack pointer (x1) and
//          start from its entry function (x2).
// x0 == 1: Continue a blocked thread, should restore its context (x1).
set_up_and_eret:
   cmp  x0, #0
   b.ne restore_registers_and_eret

   msr  SP_EL0, x1
   msr  SP_EL0, x1
   msr  ELR_EL1, x2
   mov  x3, #0
   msr  SPSR_EL1, x3
   eret  


//-----------------------------Vector table starts------------------------------
.align 11
vector_table:
// [0x000 - 0x180]: Exception from the current EL while using SP_EL0
.org vector_table+0x000
vt_sync_current_EL_SP0:
   b  .

.org vector_table+0x080
vt_irq_current_EL_SP0:
   b  .

.org vector_table+0x100
vt_fiq_current_EL_SP0:
   b  .

.org vector_table+0x180
vt_serr_current_EL_SP0:
   b  .

// [0x200 - 0x380]: Exception from the current EL while using SP_ELx
.org vector_table+0x200
vt_sync_current_EL_SPx:
   b  .

.org vector_table+0x280
vt_irq_current_EL_SPx:
   b  .

.org vector_table+0x300
vt_fiq_current_EL_SPx:
   b  .

.org vector_table+0x380
vt_serr_current_EL_SPx:
   b  .

// [0x400 - 0x580]: Exception from lower EL (AArch64)
.org vector_table+0x400
vt_sync_lower64:
   save_registers
   // Now x0 points to the start of the context frame, which will be
   // the parameter for sync_exception_handler
   bl sync_exception_handler
   b  set_up_and_eret

.org vector_table+0x480
vt_irq_lower64:
   b  .

.org vector_table+0x500
vt_fiq_lower64:
   b  .

.org vector_table+0x580
vt_serr_lower64:
   b  .

// [0x600 - 0x780]: Exception from lower EL (AArch32)
.org vector_table+0x600
vt_sync_lower32:
   b  .

.org vector_table+0x680
vt_irq_lower32:
   b  .

.org vector_table+0x700
vt_fiq_lower32:
   b  .

.org vector_table+0x780
vt_serr_lower32:
   b  .
//-----------------------------Vector table ends------------------------------

