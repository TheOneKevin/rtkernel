ENTRY(_start)
PHDRS
{
   text PT_LOAD FLAGS(5);
   rodata PT_LOAD FLAGS(4);
   data PT_LOAD FLAGS(6);
   tls PT_TLS PHDRS;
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
   } :data

   __program_end = .;
}
