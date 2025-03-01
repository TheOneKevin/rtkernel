#include <cxx/sprintf.h>
#include <cxx/utility.h>

#include "interface.h"
#include "ui_data.h"

using namespace user;

constexpr int64_t TickLength = (int64_t)core::KernelTickInterval;

// Read the time register directly for accuracy
static uint64_t read_time() {
   uint64_t time = platform::PeripheralMemoryMap.SysTimer.CHI.val();
   time <<= 32;
   time |= platform::PeripheralMemoryMap.SysTimer.CLO.val();
   return time;
}

void main() {
   // Get name server from initd
   tid_t init_tid = thread::get_parent_tid();
   tid_t ns_tid = rpc::client{init_tid}.invoke<GetNameServerTid>();
   rpc::client name_server{ns_tid};

   // Get Display from the name server
   // tid_t display_tid = name_server.invoke<WhoIs>(DisplayName);
   tid_t display_tid = name_server.invoke<WhoIs>(TaskName{"display"});
   rpc::client display{display_tid};

   int64_t total_time = 0;
   int64_t busy_time = 0;

   // Create the display payload and linebuffer builder beforehand
   DisplayPayload payload{.buffer{}};
   LineBufferBuilder builder{(uint8_t*)&payload.buffer, sizeof(payload.buffer)};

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
      builder.moveCursor(idle_coords);
      builder.printf("%lld.%lld%%", percent / 10, percent % 10);
      builder.finalize();
      display.invoke<NotifyDisplay>(payload);
      builder.reset();
   }
}
