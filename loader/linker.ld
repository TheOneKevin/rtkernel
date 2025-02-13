/**
 * !! NOTE !!
 * WE CANNOT ALIGN ANY OF THE SECTIONS IN THE LOADER OTHERWISE
 * OBJCOPY WILL MESS IT UP (both gcc and LLVM versions) BECAUSE
 * THEY USE THE FILE OFFSETS, NOT THE VMA.
 * !! NOTE !!
 */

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
      *(.bootloader.stack)
      . = ALIGN(4K);
   }

   loader_end_ = .;
}
