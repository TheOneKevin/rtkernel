.section .text
.global vector_table

// The offset is the size of all saved registers (except x30 and x31)
// Each register is 8 bytes, so the offset is 30 * 8 = 240 bytes
registers_size_offset = 0xf0

.macro save_registers
   // 1. Make some space for the 4 registers we'll save later
   sub  sp, sp, #32
   // 2. Push all the registers onto the kernel stack
   stp x28, x29, [sp, #-16]!
   stp x26, x27, [sp, #-16]!
   stp x24, x25, [sp, #-16]!
   stp x22, x23, [sp, #-16]!
   stp x20, x21, [sp, #-16]!
   stp x18, x19, [sp, #-16]!
   stp x16, x17, [sp, #-16]!
   stp x14, x15, [sp, #-16]!
   stp x12, x13, [sp, #-16]!
   stp x10, x11, [sp, #-16]!
   stp x8,  x9,  [sp, #-16]!
   stp x6,  x7,  [sp, #-16]!
   stp x4,  x5,  [sp, #-16]!
   stp x2,  x3,  [sp, #-16]!
   stp x0,  x1,  [sp, #-16]!
   // 3. Now that all the general registers are saved, clobber x0-x2 with the
   //    exception state data. We store this at slots we reserved in step 1
   mrs x0, sp_el0
   mrs x1, elr_el1
   mrs x2, spsr_el1
   stp lr, x0, [sp, #registers_size_offset]
   stp x1, x2, [sp, #registers_size_offset + 16]
   // 5. Now, we're ready to set x0 to this saved frame structure and
   //    call the C++ exception handler
   mov x0, sp
.endm

handle_lower_el_irq_exception:
   save_registers
   bl cpp_lower_irq_exc_handler
   b restore_registers_and_eret

handle_lower_el_sync_exception:
   save_registers
   bl cpp_lower_sync_exc_handler
   // implicitly branch to restore_registers_and_eret since it is just below
   // this function

restore_registers_and_eret:
   // 6. Do the opposite of steps 1, 2, 3. First, revert step 3.
   ldp  lr, x0, [sp, #registers_size_offset]
   ldp  x1, x2, [sp, #registers_size_offset + 16]
   msr  sp_el0, x0
   msr  elr_el1, x1
   msr  spsr_el1, x2
   // 7. Then, restore step 2.
   ldp x0,  x1,  [sp], #16
   ldp x2,  x3,  [sp], #16
   ldp x4,  x5,  [sp], #16
   ldp x6,  x7,  [sp], #16
   ldp x8,  x9,  [sp], #16
   ldp x10, x11, [sp], #16
   ldp x12, x13, [sp], #16
   ldp x14, x15, [sp], #16
   ldp x16, x17, [sp], #16
   ldp x18, x19, [sp], #16
   ldp x20, x21, [sp], #16
   ldp x22, x23, [sp], #16
   ldp x24, x25, [sp], #16
   ldp x26, x27, [sp], #16
   ldp x28, x29, [sp], #16
   // 8. Revert step 1.
   add sp, sp, #32
   // 9. Now we're ready to return
   eret

.macro handle_illegal_exception, kind
   save_registers
   mov x1, #\kind
   bl cpp_illegal_exc_handler
   b .
.endm

//-----------------------------Vector table starts------------------------------
// kind num see `enum ExceptionClass` defined in kernel/platform/exception.cc
.align 11
vector_table:
// [0x000 - 0x180]: Exception from the current EL while using SP_EL0
.org vector_table+0x000
vt_sync_current_EL_SP0:   handle_illegal_exception 0
.org vector_table+0x080
vt_irq_current_EL_SP0:    handle_illegal_exception 1
.org vector_table+0x100
vt_fiq_current_EL_SP0:    handle_illegal_exception 2
.org vector_table+0x180
vt_serr_current_EL_SP0:   handle_illegal_exception 3
// [0x200 - 0x380]: Exception from the current EL while using SP_ELx
.org vector_table+0x200
vt_sync_current_EL_SPx:   handle_illegal_exception 4
.org vector_table+0x280
vt_irq_current_EL_SPx:    handle_illegal_exception 5
.org vector_table+0x300
vt_fiq_current_EL_SPx:    handle_illegal_exception 6
.org vector_table+0x380
vt_serr_current_EL_SPx:   handle_illegal_exception 7
// [0x400 - 0x580]: Exception from lower EL (AArch64)
.org vector_table+0x400
vt_sync_lower_EL_aarch64: b handle_lower_el_sync_exception
.org vector_table+0x480
vt_irq_lower_EL_aarch64:  b handle_lower_el_irq_exception
.org vector_table+0x500
vt_fiq_lower_EL_aarch64:  handle_illegal_exception 10
.org vector_table+0x580
vt_serr_lower_EL_aarch64: handle_illegal_exception 11
// [0x600 - 0x780]: Exception from lower EL (AArch32)
.org vector_table+0x600
vt_sync_lower_EL_aarch32: handle_illegal_exception 12
.org vector_table+0x680
vt_irq_lower_EL_aarch32:  handle_illegal_exception 13
.org vector_table+0x700
vt_fiq_lower_EL_aarch32:  handle_illegal_exception 14
.org vector_table+0x780
vt_serr_lower_EL_aarch32: handle_illegal_exception 15
//-----------------------------Vector table ends--------------------------------
