#include <cxx/units.h>
#include <user/rpc.h>
#include <user/thread.h>
#include <user/print.h>

using namespace user;
constexpr int64_t TickLength = (int64_t)core::KernelTickInterval;

static uint64_t read_time() {
   uint64_t time = platform::PeripheralMemoryMap.SysTimer.CHI.val();
   time <<= 32;
   time |= platform::PeripheralMemoryMap.SysTimer.CLO.val();
   return time;
}

void main() {
   int64_t total_time = 0;
   int64_t busy_time = 0;

   while (true) {
      auto start = read_time();
      thread::yield();
      asm volatile("wfi");
      auto delta = read_time() - start;
      auto busy_approx = cxx::max<int64_t>((int64_t)delta - TickLength, 0LL);
      total_time += delta;
      busy_time += busy_approx;

      const int64_t idle_time_num = total_time - busy_time;
      const int64_t percent = (idle_time_num * 1000ULL) / total_time;
      (void) percent;
      // print("Idle Time: %lld.%lld%% (%06lld)\r", percent/10, percent%10, delta);
   }
}
