ENTRY(kernel_main)
SECTIONS
{
   . = 0xffff800000000000;
   kernel_start_ = .;

   .text ALIGN (4K) :
   {
      *(.multiboot)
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
      init_array_start_ = .;
      KEEP (*(SORT(.init_array.*)))
      KEEP (*(.init_array ))
      init_array_end_ = .;
   }

   .bss ALIGN (4K) :
   {
      *(COMMON)
      *(.bss*)
      *(.gnu.linkonce.b.*)
   }

   kernel_end_ = .;
}
