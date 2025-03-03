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

   .eh_frame_hdr :
   {
      __eh_frame_hdr_start = .;
      *(.eh_frame_hdr*)
      __eh_frame_hdr_end = .;
   } :data

   .eh_frame :
   {
      __eh_frame_start = .;
      *(.eh_frame*)
      __eh_frame_end = .;
   } :data

   .gcc_except_table :
   {
      *(.gcc_except_table*)
   } :data

   __program_end = .;
}
