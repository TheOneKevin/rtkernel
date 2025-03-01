#include <libkernel/measure.h>
#include <user/print.h>
#include <user/syscalls.h>

void main() {
   uint64_t addr = user::syscalls::AwaitEvent(Event::KCOUNTER_MAP);
   uint64_t virt = user::syscalls::AwaitEvent(Event::KCOUNTER_OFFSET);
   uint64_t size = user::syscalls::AwaitEvent(Event::KCOUNTER_LENGTH);
   user::print("Kernel counter location: %llX\r\n", addr);
   user::print("Number of counters: %lld\r\n", size);
   user::print("Kernel address of counters: %llX\r\n", virt);
   auto arr = (libkernel::PerfSymbol const*)addr;
   for (size_t i = 0; i < size; i++) {
      auto name = (const char*)(arr[i].name_addr - virt + addr);
      auto monitor = (libkernel::PerfMonitor*)(arr[i].monitor_addr - virt + addr);
      user::print("%s[%d] @ 0x%llX\r\n", name, (int) arr[i].size, monitor);
   }
}
