#include <cstdio>

#include "core/constants.h"
#include "libkernel/measure.h"
#include "rpc_wrapper/interface.h"
#include "tc.h"
#include "user/rpc.h"
#include "user/services.h"
#include "user/syscalls.h"
#include "user/thread.h"

static void server_main() {
   // Set the output to be fully buffered
   std::setvbuf(stdout, nullptr, _IOFBF, 0);
   // Clear the screen
   std::printf("\033[?25l\033[2J\033[1;1H");
   // Render it initially
   GetTC1App().render();
   // Listen forever
   while (true) {
      user::rpc::server().listen_once();
   }
}

static void input_client_main() {
   user::rpc::client client{user::thread::get_parent_tid()};
   client.silence_all_logs();
   while (true) {
      char c = getc(stdin);
      try {
         client.invoke<HandleInput>(c);
      } catch (...) {
         user::thread::exit();
      }
   }
}

static void time_client_main() {
   user::rpc::client client{user::thread::get_parent_tid()};
   client.silence_all_logs();
   while (true) {
      user::services::delay(tick_t{100_ms});
      auto time = user::services::time();
      try {
         client.invoke<HandleTimeUpdate>(time);
      } catch (...) {
         user::thread::exit();
      }
   }
}

static void idle_client_main() {
   uint64_t addr = user::syscalls::AwaitEvent(Event::KCOUNTER_MAP);
   uint64_t virt = user::syscalls::AwaitEvent(Event::KCOUNTER_OFFSET);
   uint64_t size = user::syscalls::AwaitEvent(Event::KCOUNTER_LENGTH);
   auto arr = (libkernel::PerfSymbol const*)addr;
   libkernel::PerfMonitor* idle_thread_time = nullptr;
   libkernel::PerfMonitor* total_thread_time = nullptr;
   for (size_t i = 0; i < size; i++) {
      auto name = (const char*)(arr[i].name_addr - virt + addr);
      auto monitor = (libkernel::PerfMonitor*)(arr[i].monitor_addr - virt + addr);
      if (!strcmp(name, "idle_thread_time")) {
         idle_thread_time = monitor;
      } else if (!strcmp(name, "total_thread_time")) {
         total_thread_time = monitor;
      }
   }
   if (idle_thread_time == nullptr || total_thread_time == nullptr) {
      throw std::runtime_error{"Oops"};
   }
   user::rpc::client client{user::thread::get_parent_tid()};
   client.silence_all_logs();
   while (true) {
      user::services::delay(tick_t{3_s});
      try {
         client.invoke<HandleIdleUpdate>(idle_thread_time->stats.total,
                                         total_thread_time->stats.total);
      } catch (...) {
         user::thread::exit();
      }
   }
}

static void track_updater_main() {
   user::rpc::client client{user::thread::get_parent_tid()};
   user::rpc::client& marklin = user::services::who_is("/dev/marklin");
   client.silence_all_logs();
   while (true) {
      auto st = marklin.invoke<rpc_wrapper::marklin::QueryState>();
      try {
         client.invoke<HandleTrackUpdate>(st);
      } catch (...) {
         user::thread::exit();
      }
      user::services::delay(tick_t{100_ms});
   }
}

void main() {
   using namespace user;
   // If the number of arguments is 1, then we're the server
   if (thread::argc() == 1) {
      // Spawn the client notifiers
      {
         thread::args args{};
         args.putarg("io");
         thread::create(11, thread::current_name(), args);
      }
      {
         thread::args args{};
         args.putarg("time");
         thread::create(11, thread::current_name(), args);
      }
      {
         thread::args args{};
         args.putarg("idle");
         thread::create(29, thread::current_name(), args);
      }
      {
         thread::args args{};
         args.putarg("track_updater");
         thread::create(29, thread::current_name(), args);
      }

      // Wait for the system to settle down a little
      user::services::delay(10_ticks);
      // Install the event handlers
      user::rpc::server().add_handler<HandleInput>();
      user::rpc::server().add_handler<HandleTimeUpdate>();
      user::rpc::server().add_handler<HandleIdleUpdate>();
      user::rpc::server().add_handler<HandleTrackUpdate>();
      // Run it!
      server_main();
   } else {
      auto arg1 = thread::argv(1);
      if (arg1 == "io") {
         input_client_main();
      } else if (arg1 == "time") {
         time_client_main();
      } else if (arg1 == "idle") {
         idle_client_main();
      } else if (arg1 == "track_updater") {
         track_updater_main();
      }
   }
}
