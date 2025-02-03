ENTRY(_start)
SECTIONS
{
   . = 0x80000;
   loader_begin_ = .;

   .text :
   {
      *(.text.boot)
      *(.text*, .gnu.linkonce.t.*)
   }

   .rodata :
   {
      *(.rodata*, .gnu.linkonce.r.*)
   }

   .init_array :
   {
      init_array_start_ = .;
      KEEP (*(SORT(.init_array.*)))
      KEEP (*(.init_array ))
      init_array_end_ = .;
   }

   .data :
   {
      *(.data*, .gnu.linkonce.d.*)
   }

   .bss :
   {
      *(COMMON)
      *(.bss*, .gnu.linkonce.b.*)
      *(.bootloader_stack)
   }

   loader_end_ = .;
}
