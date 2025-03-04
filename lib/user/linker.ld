ENTRY(_start)
PHDRS
{
   text PT_LOAD FLAGS(5);
   rodata PT_LOAD FLAGS(4);
   data PT_LOAD FLAGS(6);
   tls PT_TLS FLAGS(6);
}

SECTIONS
{
   . = 0x40000;

   .text :
   {
      *(.text*)
      *(.gnu.linkonce.t.*)
   } :text

   . = ALIGN(4K);

   .rodata :
   {
      *(.rodata*)
      *(.gnu.linkonce.r.*)
   } :rodata

   .init_fini_array :
   {
      __init_array_start = .;
      KEEP (*(SORT(.init_array.*)))
      KEEP (*(.init_array ))
      __init_array_end = .;
      __fini_array_start = .;
      KEEP (*(SORT(.fini_array.*)))
      KEEP (*(.fini_array ))
      __fini_array_end = .;
   } :rodata

   .eh_frame :
   {
      __eh_frame_start = .;
      *(.eh_frame)
      __eh_frame_end = .;
   } :rodata

   .gcc_except_table :
   {
      *(.gcc_except_table*)
   } :rodata

   . = ALIGN(4K);

   .data :
   {
      *(.data*)
      *(.gnu.linkonce.d.*)
   } :data

   .bss :
   {
      *(COMMON)
      *(.bss*)
      *(.gnu.linkonce.b.*)
   } :data

   .tls :
   {
      *(.tdata*)
      *(.tbss*)
   } :tls

   __program_end = .;
}
