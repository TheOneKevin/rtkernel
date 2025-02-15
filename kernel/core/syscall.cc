#include <cxx/new.h>
#include <cxx/units.h>
#include <tar/tar.h>

#include "core/event.h"
#include "core/slab.h"
#include "core/syscalls.h"
#include "core/thread.h"
#include "user/syscalls.h"

using namespace core::thread;

//===----------------------------------------------------------------------===//
// Static helper functions
//===----------------------------------------------------------------------===//

static void hexdump(uint8_t* buf, unsigned rows) {
   for (unsigned row = 0; row < rows; row++) {
      libkernel::log(
            LL::DEBUG,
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

//===----------------------------------------------------------------------===//
// Public API
//===----------------------------------------------------------------------===//

void core::syscalls::Create(int priority, uint64_t entry) {
   Thread* current = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Priority = %d, Entry = 0x%llX\r\n", current->user_tid,
                  priority, entry);
   auto tar_header = reinterpret_cast<tar::PosixHeader const*>(entry);
   auto name = tar_header->name;
   auto file_ptr = reinterpret_cast<uint8_t*>(entry) + 512;
   auto new_tid_r = thread::create(name, file_ptr, priority);

   if (new_tid_r.status() == E::INVALID_ARGUMENT) [[unlikely]] {
      current->set_retcode(static_cast<uint64_t>(-1));
   } else if (!new_tid_r) [[unlikely]] {
      current->set_retcode(static_cast<uint64_t>(-2));
   } else {
      current->set_retcode(new_tid_r.unwrap());
   }
   add_back_to_ready_queue(schedule());
}

void core::syscalls::MyTid() {
   Thread* current = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", current->user_tid);
   current->set_retcode(current->user_tid);
}

void core::syscalls::MyParentTid() {
   Thread* current = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", current->user_tid);
   current->set_retcode(current->user_pid);
}

void core::syscalls::Yield() {
   Thread* current = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", current->user_tid);
   add_back_to_ready_queue(schedule());
}

void core::syscalls::Exit() {
   Thread* current = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld]\r\n", current->user_tid);
   exit(current);
   schedule();
}

void core::syscalls::Send(tid_t tid, const void* msg, size_t msglen, void* reply, size_t replylen) {
   Thread* caller = get_current_thread();
   if (caller->user_tid == tid) {
      // Cannot send message to self
      caller->set_retcode(-1);
      return;
   }
   libkernel::log(LL::SYSCALL, "[Thread %lld] Tid = %lld, Msglen = %d, Replylen = %d\r\n",
                  caller->user_tid, (int64_t)tid, msglen, replylen);

   // 1. Grab the thread and check if it exists
   if (tid < 0 || tid >= MaxThreadsNum) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }

   auto recv_r = get_thread_by_tid(tid);
   if (!recv_r) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }

   Thread* recv = recv_r.unwrap();
   if (recv->state == Thread::State::INVALID) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }

   // Remove the received from the queue
   remove_from_ready_queue(recv);

   // 2. Bounds sanity check
   if (msglen < 0 || msglen > MaxMessageLength || replylen < 0 || replylen > MaxMessageLength) {
      caller->set_retcode(static_cast<uint64_t>(-2));
      return;
   }

   // 3. Copy the message into the current task's IPC buffer
   cxx::memcpy(caller->ipc.buf, msg, msglen);
   caller->ipc.send.msg_len = msglen;
   caller->ipc.send.expected_reply_len = replylen;
   caller->ipc.send.user_reply_buf = reinterpret_cast<char*>(reply);
   caller->ipc.send.receiver = recv;
   hexdump(caller->ipc.buf, cxx::align_up(msglen, 16UL) / 16);

   // 4. Check the receiver thread to see if it's waiting on us
   // a) If it is, then stuff the return code from the Receive syscall.
   //    Switch to the receiver and dump the message into the userspace buffer.
   //    Then wait for the receiver to reply.
   // b) Otherwise, put the sender in receiver's mailbox and wait.
   if (recv->state == Thread::State::WAITING) {
      caller->state = Thread::State::WAITING;
      caller->ipc.state = Ipc::State::AWAIT_REPLY;
      assert(recv->ipc.state == Ipc::State::AWAIT_SEND, "Receiver thread is not waiting for send");

      int actual_size = cxx::min(msglen, recv->ipc.receive.expected_send_len);
      recv->state = Thread::State::READY;
      recv->set_retcode(actual_size);
      thread::switch_to(recv);
      cxx::memcpy(recv->ipc.receive.user_send_buf, caller->ipc.buf, actual_size);
      *(recv->ipc.receive.user_tid_buf) = caller->user_tid;

   } else {
      caller->state = Thread::State::WAITING;
      caller->ipc.state = Ipc::State::AWAIT_RECEIVE;

      auto node_buf = slab::alloc<NodeTid>();
      assert(node_buf, "Failed to allocate NodeTid");
      recv->mailbox.push_back(new (node_buf.unwrap()) NodeTid{caller->user_tid});
      thread::switch_to(recv);
   }
}

void core::syscalls::Receive(tid_t* tid, void* msg, size_t msglen) {
   Thread* caller = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Msglen = %d, IsWaiting = %s\r\n", caller->user_tid,
                  msglen, caller->mailbox.empty() ? "Yes" : "No");

   // 1. If there's no sender in the mailbox, put this thread into WAITING
   if (caller->mailbox.empty()) {
      caller->state = Thread::State::WAITING;
      caller->ipc.state = Ipc::State::AWAIT_SEND;
      caller->ipc.receive.user_tid_buf = tid;
      caller->ipc.receive.user_send_buf = reinterpret_cast<char*>(msg);
      caller->ipc.receive.expected_send_len = msglen;
      schedule();
      return;
   }

   // 2. Otherwise, pop 1 thread from the mailbox and copy the message
   NodeTid* node_tid = caller->mailbox.pop_front();
   int64_t sender_tid = node_tid->tid;
   slab::free(node_tid);

   auto sender_r = get_thread_by_tid(sender_tid);
   assert(sender_r, "Failed to get the sender thread");

   Thread* sender = sender_r.unwrap();
   assert(sender->state == Thread::State::WAITING, "Sender thread is not waiting");
   assert(sender->ipc.state == Ipc::State::AWAIT_RECEIVE,
          "Sender thread is not waiting for receive");

   int actual_size = cxx::min(msglen, sender->ipc.send.msg_len);
   cxx::memcpy(msg, sender->ipc.buf, actual_size);
   *tid = sender->user_tid;
   caller->set_retcode(actual_size);
   sender->ipc.state = Ipc::State::AWAIT_REPLY;
}

void core::syscalls::Reply(tid_t tid, void* reply, size_t replylen) {
   Thread* caller = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Tid = %lld, Replylen = %d\r\n", caller->user_tid,
                  (int64_t)tid, replylen);

   // 1. Grab the TID and see if there's a reply at all. Do some validity
   // checks on the TID and threads.
   if (tid < 0 || tid >= MaxThreadsNum) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   auto sender_r = get_thread_by_tid(tid);
   if (!sender_r) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   Thread* sender = sender_r.unwrap();
   if (sender->state == Thread::State::INVALID) {
      caller->set_retcode(static_cast<uint64_t>(-1));
      return;
   }
   if (sender->ipc.state != Ipc::State::AWAIT_REPLY || sender->ipc.send.receiver != caller) {
      caller->set_retcode(static_cast<uint64_t>(-2));
      return;
   }
   assert(sender->state == Thread::State::WAITING, "Sender thread is not waiting");
   assert(sender->ipc.state == Ipc::State::AWAIT_REPLY, "Sender thread is not waiting for reply");

   // 2. Stuff the reply into the sender thread
   int actual_size = cxx::min(replylen, sender->ipc.send.expected_reply_len);
   cxx::memcpy(sender->ipc.buf, reply, actual_size);
   hexdump((uint8_t*)reply, cxx::align_up(replylen, 16UL) / 16);

   // 3. Set the return code for Send() and Reply()
   sender->set_retcode(replylen);
   caller->set_retcode(actual_size);

   // 4. Switch to the sender thread and copy the reply into its address space
   sender->state = Thread::State::READY;
   sender->ipc.state = Ipc::State::INITIAL;
   add_back_to_ready_queue(switch_to(sender));
   cxx::memcpy(sender->ipc.send.user_reply_buf, sender->ipc.buf, actual_size);
}

void core::syscalls::AwaitEvent(int event_id) {
   Thread* current = get_current_thread();
   libkernel::log(LL::SYSCALL, "[Thread %lld] Event ID = %d\r\n", current->user_tid, event_id);

   auto event = static_cast<user::syscalls::Event>(event_id);
   if (core::event::install(current, event)) {
      schedule();
   } else {
      current->set_retcode(static_cast<uint64_t>(-1));
   }
}
