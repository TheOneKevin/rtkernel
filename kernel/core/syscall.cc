#include <cxx/new.h>
#include <cxx/units.h>
#include <tar/tar.h>

#include "core/event.h"
#include "core/syscalls.h"
#include "core/thread.h"
#include "user/syscalls.h"

using namespace core::thread;
using TState = core::thread::Thread::State;
using IState = core::thread::Ipc::State;

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static constexpr uint8_t clean(uint8_t c) {
   if (c >= 32 && c <= 126) return c;
   return '.';
}

static void hexdump(uint8_t* buf, unsigned rows) {
   for (unsigned row = 0; row < rows; row++) {
      libkernel::log(
            LL::DEBUG,
            "%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X | "
            "%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c\r\n",
            (int)buf[0], (int)buf[1], (int)buf[2], (int)buf[3], (int)buf[4], (int)buf[5],
            (int)buf[6], (int)buf[7], (int)buf[8], (int)buf[9], (int)buf[10], (int)buf[11],
            (int)buf[12], (int)buf[13], (int)buf[14], (int)buf[15], clean(buf[0]), clean(buf[1]),
            clean(buf[2]), clean(buf[3]), clean(buf[4]), clean(buf[5]), clean(buf[6]),
            clean(buf[7]), clean(buf[8]), clean(buf[9]), clean(buf[10]), clean(buf[11]),
            clean(buf[12]), clean(buf[13]), clean(buf[14]), clean(buf[15]));
      buf += 16;
   }
}

//===----------------------------------------------------------------------===//
// Public API
//===----------------------------------------------------------------------===//

void core::syscalls::Create(int priority, uint64_t entry) {
   auto cur = cur_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Priority = %d, Entry = 0x%llX\r\n", cur->user_tid,
                  priority, entry);
   auto tar_header = reinterpret_cast<tar::PosixHeader const*>(entry);
   auto name = tar_header->name;
   auto file_ptr = reinterpret_cast<uint8_t*>(entry) + 512;
   auto new_tid_r = thread::create(name, file_ptr, priority);

   if (new_tid_r.status() == E::INVALID_ARGUMENT) [[unlikely]] {
      cur->set_retcode(static_cast<uint64_t>(-1));
   } else if (!new_tid_r) [[unlikely]] {
      cur->set_retcode(static_cast<uint64_t>(-2));
   } else {
      cur->set_retcode(new_tid_r.unwrap());
   }
}

void core::syscalls::MyTid() {
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", cur_thread()->user_tid);
   cur_thread()->set_retcode(cur_thread()->user_tid);
}

void core::syscalls::MyParentTid() {
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", cur_thread()->user_tid);
   cur_thread()->set_retcode(cur_thread()->user_pid);
}

void core::syscalls::Yield() {
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", cur_thread()->user_tid);
   auto cur = cur_thread();
   cur->remove_from_scheduler();
   cur->add_to_scheduler();
}

void core::syscalls::Exit() {
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", cur_thread()->user_tid);
   cur_thread()->destory();
}

void core::syscalls::Send(tid_t tid, const void* msg, size_t msglen, void* reply, size_t replylen) {
   // 1a. Cannot send message to self
   auto caller = cur_thread();
   if (caller->user_tid == tid) {
      caller->set_retcode(-1);
      return;
   }
   libkernel::log(LL::SYSCALL, "[Thread %lld] Tid = %lld, Msglen = %d, Replylen = %d\r\n",
                  caller->user_tid, (int64_t)tid, msglen, replylen);

   // 1b. Grab the thread and check if it exists
   auto recv_r = get_thread_by_tid(tid);
   if (!recv_r) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   auto recv = recv_r.unwrap();

   // 1d. Bounds sanity check
   if (msglen < 0 || msglen > MaxMessageLength || replylen < 0 || replylen > MaxMessageLength) {
      caller->set_retcode(static_cast<uint64_t>(-2));
      return;
   }

   // 2. Copy the message into the current task's IPC buffer
   cxx::memcpy(caller->ipc.buf, msg, msglen);
   caller->ipc.send.msg_len = msglen;
   caller->ipc.send.expected_reply_len = replylen;
   caller->ipc.send.user_reply_buf = reinterpret_cast<char*>(reply);
   caller->ipc.send.receiver = recv;
   hexdump(caller->ipc.buf, cxx::align_up(msglen, 16UL) / 16);

   // 3. Enqueue this thread onto the receiver's mailbox
   caller->remove_from_scheduler();
   caller->state = TState::IPC_WAIT;
   caller->ipc.state = IState::AWAIT_RECEIVE;
   recv->mailbox.push_back(caller);
   if (recv->ipc.state == IState::AWAIT_SEND) {
      libkernel::log(LL::DEBUG, "Setting [TID=%lld] state to IPC_DEFERRED\r\n", recv->user_tid);
      assert(recv->state == TState::IPC_WAIT);
      recv->add_to_scheduler();
      recv->ipc.state = IState::SENT;
      recv->state = TState::IPC_DEFERRED;
   }
}

void core::syscalls::Receive(tid_t* tid, void* msg, size_t msglen) {
   auto caller = cur_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Msglen = %d, IsWaiting = %s\r\n", caller->user_tid,
                  msglen, caller->mailbox.empty() ? "Yes" : "No");

   // 1. Set up the IPC parameters in the receiver thread
   caller->ipc.receive.user_tid_buf = tid;
   caller->ipc.receive.user_send_buf = reinterpret_cast<char*>(msg);
   caller->ipc.receive.expected_send_len = msglen;

   // 2. If there's no sender in the mailbox, put this thread into WAITING
   if (caller->mailbox.empty()) {
      caller->remove_from_scheduler();
      caller->state = TState::IPC_WAIT;
      caller->ipc.state = Ipc::State::AWAIT_SEND;
      return;
   }

   // 3. Otherwise, pop 1 thread from the mailbox and copy the message
   const auto rc = caller->receive_one_mailbox();
   caller->set_retcode(rc);
}

void core::syscalls::Reply(tid_t tid, void* reply, size_t replylen) {
   auto caller = cur_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Tid = %lld, Replylen = %d\r\n", caller->user_tid,
                  (int64_t)tid, replylen);

   // 1. Grab the target (i.e., the sender of the SRR cycle)
   auto sender_r = get_thread_by_tid(tid);
   if (!sender_r) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   auto sender = sender_r.unwrap();
   if (sender->ipc.state != IState::AWAIT_REPLY || sender->ipc.send.receiver != caller) {
      caller->set_retcode(static_cast<uint64_t>(-2));
      return;
   }
   assert(sender->state == TState::IPC_WAIT);

   // 2. Keep the response in our own buffer because we cannot complete the
   // Reply() until the sender is scheduled
   int actual_size = cxx::min(replylen, sender->ipc.send.expected_reply_len);
   cxx::memcpy(sender->ipc.buf, reply, actual_size);
   hexdump((uint8_t*)reply, cxx::align_up(replylen, 16UL) / 16);

   // 3. Set the return code for Send() and Reply()
   sender->set_retcode(replylen);
   caller->set_retcode(actual_size);

   // 4. Let the sender know the receiver has replied
   sender->ipc.send.msg_len = replylen;
   sender->add_to_scheduler();
   sender->state = TState::IPC_DEFERRED;
   sender->ipc.state = IState::REPLIED;
}

void core::syscalls::AwaitEvent(int event_id) {
   libkernel::log(LL::SYSCALL, "[Thread %lld] Event ID = %d\r\n", cur_thread()->user_tid, event_id);
   const auto event = static_cast<user::syscalls::Event>(event_id);
   if (!core::event::install(cur_thread(), event)) {
      cur_thread()->set_retcode(static_cast<uint64_t>(-1));
   }
}
