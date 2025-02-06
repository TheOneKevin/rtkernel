ENTRY(_start)
SECTIONS
{
   . = 0x80000;

   .text ALIGN (4K) :
   {
      *(.text*)
      *(.gnu.linkonce.t.*)
   }

   .rodata ALIGN (4K) :
   {
      *(.rodata*)
      *(.gnu.linkonce.r.*)
   }

   .data ALIGN (4K) :
   {
      *(.data*)
      *(.gnu.linkonce.d.*)
   }

   .init_array ALIGN (4K) :
   {
      __init_array_start = .;
      KEEP (*(SORT(.init_array.*)))
      KEEP (*(.init_array ))
      __init_array_end = .;
   }

   .bss ALIGN (4K) :
   {
      *(COMMON)
      *(.bss*)
      *(.gnu.linkonce.b.*)
   }

   __program_end = .;
}
