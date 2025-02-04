#include <cxx/string.h>
#include <libkernel/assert.h>
#include <libkernel/stdio.h>
#include <user/thread.h>

#include "platform/platform.h"

constexpr int N = 512;

static int get_partner_tid() {
   int out_tid;
   int tid;
   user::thread::receive(&tid, (char*)&out_tid, 4);
   user::thread::reply(tid, (char*)&tid, 4);
   assert(tid >= 0 && out_tid >= 0);
   return out_tid;
}

static inline uint64_t read_timer() {
   return (((uint64_t)platform::PeripheralMemoryMap.SysTimer.CHI.val()) << 32) |
          ((uint64_t)platform::PeripheralMemoryMap.SysTimer.CLO.val());
}

template <int MsgSize, bool SendFirst>
void sender() {
   char msg[MsgSize];
   char rep[MsgSize];
   int receiver_tid = get_partner_tid();
   cxx::memset(msg, 0xA0, MsgSize);
   if constexpr (!SendFirst) {
      user::thread::yield();
   }
   uint64_t average = 0;
   for (int i = 0; i < N; i++) {
      auto start = read_timer();
      user::thread::send(receiver_tid, msg, MsgSize, rep, MsgSize);
      auto elapsed = read_timer() - start;
      if(i > N / 2)
         average += elapsed;
   }
   libkernel::out("Average Time = %lld us\r\n", average / (N / 2));
   (void)get_partner_tid();
   user::thread::exit();
}

template <int MsgSize, bool SendFirst>
void receiver() {
   int tid;
   char msg[MsgSize];
   char rep[MsgSize];
   cxx::memset(rep, 0xA0, MsgSize);
   if constexpr (SendFirst) {
      user::thread::yield();
   }
   for (int i = 0; i < N; i++) {
      user::thread::receive(&tid, msg, MsgSize);
      user::thread::reply(tid, rep, MsgSize);
   }
   user::thread::exit();
}

template <int MsgSize, bool SendFirst>
static void spawn_test() {
   libkernel::out("Running Test: MsgSize = %d, SendFirst = %s\r\n", MsgSize,
                  SendFirst ? "Yes" : "No");
   auto sender_tid = user::thread::create(0, &sender<MsgSize, SendFirst>);
   auto receiver_tid = user::thread::create(0, &receiver<MsgSize, SendFirst>);
   libkernel::out("Sender = %d, Receiver = %d\r\n", sender_tid, receiver_tid);
   assert(sender_tid > 0 && receiver_tid > 0);
   char reply[4];
   user::thread::send(sender_tid, (char*)&receiver_tid, 4, reply, 4);
   user::thread::send(sender_tid, (char*)&receiver_tid, 4, reply, 4);
}

extern "C" [[noreturn]] void entry_thread() {
   spawn_test<4, true>();
   spawn_test<4, false>();
   spawn_test<64, true>();
   spawn_test<64, false>();
   spawn_test<256, true>();
   spawn_test<256, false>();
   libkernel::out("End of tests\r\n");
   for (;;) user::thread::yield();
}
