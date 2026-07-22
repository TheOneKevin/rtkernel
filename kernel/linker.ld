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
      __init_array_start = .;
      KEEP (*(SORT(.init_array.*)))
      KEEP (*(.init_array ))
      __init_array_end = .;
   }

   .data ALIGN (4K) :
   {
      *(.data*)
      *(.gnu.linkonce.d.*)
   }

   .kcounters ALIGN (4K) :
   {
      perf_monitor_start_ = .;
      perf_monitor_idx_start_ = .;
      KEEP (*(kcounters.idx))
      perf_monitor_idx_end_ = .;
      KEEP (*(kcounters.ctrs))
      KEEP (*(kcounters.strs))
      perf_monitor_end_ = .;
   }

   .bss ALIGN (4K) :
   {
      *(COMMON)
      *(.bss*)
      *(.gnu.linkonce.b.*)
   }

   kernel_end_ = .;
}
