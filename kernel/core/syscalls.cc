#include "core/syscalls.h"

#include <cxx/new.h>
#include <cxx/units.h>
#include <libkernel/stdio.h>

#include "core/thread.h"
#include "cxx/string.h"
#include "cxx/util.h"

using namespace core::thread;

static void hexdump(uint8_t *buf, int rows) {
   for (int row = 0; row < rows; row++) {
      libkernel::log(
            "%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X | "
            "%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c\r\n",
            (int)buf[0], (int)buf[1], (int)buf[2], (int)buf[3], (int)buf[4], (int)buf[5],
            (int)buf[6], (int)buf[7], (int)buf[8], (int)buf[9], (int)buf[10], (int)buf[11],
            (int)buf[12], (int)buf[13], (int)buf[14], (int)buf[15], buf[0] == 0 ? '.' : buf[0],
            buf[1] == 0 ? '.' : buf[1], buf[2] == 0 ? '.' : buf[2], buf[3] == 0 ? '.' : buf[3],
            buf[4] == 0 ? '.' : buf[4], buf[5] == 0 ? '.' : buf[5], buf[6] == 0 ? '.' : buf[6],
            buf[7] == 0 ? '.' : buf[7], buf[8] == 0 ? '.' : buf[8], buf[9] == 0 ? '.' : buf[9],
            buf[10] == 0 ? '.' : buf[10], buf[11] == 0 ? '.' : buf[11],
            buf[12] == 0 ? '.' : buf[12], buf[13] == 0 ? '.' : buf[13],
            buf[14] == 0 ? '.' : buf[14], buf[15] == 0 ? '.' : buf[15]);
      buf += 16;
   }
}

void core::syscalls::Create(int priority, uint64_t entry) {
   auto caller = current_thread();
   libkernel::log("[%lld] Priority = %d, Entry = 0x%llX\r\n", caller->user_tid, priority, entry);
   auto thread_boxed = core::thread::create("new thread", entry, priority);
   if (!thread_boxed) {
      caller->set_retcode(-2);
      return;
   }
   auto thread = thread_boxed.unwrap();
   add_to_queue(thread);
   caller->set_retcode(thread->user_tid);
}

void core::syscalls::Send(int tid, const char *msg, int msglen, char *reply, int replylen) {
   auto caller = current_thread();
   libkernel::log("[%lld] Tid = %lld, Msglen = %d, Replylen = %d\r\n", caller->user_tid, tid,
                  msglen, replylen);
   // 1. Grab the thread and check if it exists
   if (tid < 0 || tid >= MaxNumThreads) {
      caller->set_retcode(-1);
      return;
   }
   auto recv = get_thread_by_id(tid);
   if (recv->state == Thread::State::INVALID) {
      caller->set_retcode(-1);
      return;
   }

   // 2. Bounds sanity check
   if (msglen < 0 || msglen > MaxMessageLength || replylen < 0 || replylen > MaxMessageLength) {
      caller->set_retcode(-2);
      return;
   }

   // 3. Copy the message into the current task's IPC mailbox
   cxx::memcpy(caller->ipc.buf, msg, msglen);
   caller->ipc.send.msg_len = msglen;
   caller->ipc.send.expected_reply_len = replylen;
   caller->ipc.send.user_reply_buf = reply;
   caller->ipc.send.receiver = recv;
   hexdump(caller->ipc.buf, cxx::align_up(msglen, 16) / 16);

   // 4. Check the receiving thread to see if it's waiting on us
   // a) If it is, then stuff the return code from the Receive syscall.
   //    Switch-to the thread and dump the message into the userspace buffer.
   // b) Otherwise, put the sender in receiver's mailbox and wait.
   if (recv->state == Thread::State::WAITING) {
      caller->ipc.state = Ipc::State::AWAIT_REPLY;
      caller->state = Thread::State::WAITING;
      switch_to(recv);
      assert(recv->ipc.state == Ipc::State::AWAIT_SEND);
      auto actual_size = cxx::min((size_t)msglen, recv->ipc.receive.expected_send_len);
      cxx::memcpy(recv->ipc.receive.user_send_buf, caller->ipc.buf, actual_size);
      recv->state = Thread::State::RUNNING;
      *recv->ipc.receive.user_tid_buf = caller->user_tid;
      recv->set_retcode(actual_size);
   } else {
      caller->ipc.state = Ipc::State::AWAIT_RECEIVE;
      caller->state = Thread::State::WAITING;
      recv->mailbox.push_back(caller);
      switch_to(recv);
   }
}

void core::syscalls::Receive(int *tid, char *msg, int msglen) {
   auto caller = current_thread();
   libkernel::log("[%lld] Msglen = %d, IsWaiting = %s\r\n", caller->user_tid, msglen,
                  caller->mailbox.empty() ? "Yes" : "No");

   // 1. If there's no sender in the mailbox, put this thread into waiting and
   //    remove it from the scheduling queue.
   if (caller->mailbox.empty()) {
      caller->state = Thread::State::WAITING;
      caller->ipc.state = Ipc::State::AWAIT_SEND;
      caller->ipc.receive.user_tid_buf = tid;
      caller->ipc.receive.user_send_buf = msg;
      caller->ipc.receive.expected_send_len = msglen;
      schedule(true);
      return;
   }

   // 2. Otherwise, pop 1 thread from the mailbox and copy the message
   auto sender = caller->mailbox.pop_back();
   assert(sender->state == Thread::State::WAITING);
   assert(sender->ipc.state == Ipc::State::AWAIT_RECEIVE);
   auto actual_size = cxx::min((size_t)msglen, sender->ipc.send.msg_len);
   cxx::memcpy(msg, sender->ipc.buf, actual_size);
   *tid = sender->user_tid;
   caller->set_retcode(actual_size);
   sender->ipc.state = Ipc::State::AWAIT_REPLY;

   // 3. Only reschedule after reply
}

void core::syscalls::Reply(int tid, void *reply, int replylen) {
   auto caller = current_thread();
   libkernel::log("[%lld] Tid = %lld, Replylen = %d\r\n", caller->user_tid, tid, replylen);

   // 1. Grab the TID and see if there's a reply at all
   if (tid < 0 || tid > MaxNumThreads) {
      caller->set_retcode(-1);
      return;
   }
   auto sender = get_thread_by_id(tid);
   if (sender->state == Thread::State::INVALID) {
      caller->set_retcode(-1);
      return;
   }
   if (sender->ipc.state != Ipc::State::AWAIT_REPLY || sender->ipc.send.receiver != caller) {
      caller->set_retcode(-2);
      return;
   }
   assert(sender->state == Thread::State::WAITING);

   // 2. Stuff the reply into the sender thread
   hexdump((uint8_t *)reply, cxx::align_up(replylen, 16) / 16);
   auto actual_size = cxx::min((size_t)replylen, sender->ipc.send.expected_reply_len);
   cxx::memcpy(sender->ipc.buf, reply, actual_size);
   add_to_queue(switch_to(sender));
   cxx::memcpy(sender->ipc.send.user_reply_buf, sender->ipc.buf, actual_size);
   sender->state = Thread::State::RUNNING;
   sender->ipc.state = Ipc::State::INITIAL;
   sender->set_retcode(actual_size);
}
