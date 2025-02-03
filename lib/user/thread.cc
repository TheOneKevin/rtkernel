#include <stdint.h>
#include <user/syscalls.h>
#include <user/thread.h>

int user::thread::create(int priority, void (*function)()) {
   int thread_id = 0;
   asm volatile("svc %3"
                : "=r"(thread_id)
                : "r"(priority), "r"(function),
                  "i"(user::SystemCallId::THREAD_CREATE)
                : "memory");
   return thread_id;
}

int user::thread::my_tid() {
   int thread_id = 0;
   asm volatile("svc %1"
                : "=r"(thread_id)
                : "i"(user::SystemCallId::THREAD_MY_TID)
                : "memory");
   return thread_id;
}

int user::thread::my_parent_tid() {
   int thread_id = 0;
   asm volatile("svc %1"
                : "=r"(thread_id)
                : "i"(user::SystemCallId::THREAD_MY_PARENT_TID)
                : "memory");
   return thread_id;
}

void user::thread::yield() {
   asm volatile("svc %0" : : "i"(user::SystemCallId::THREAD_YIELD) : "memory");
   __builtin_unreachable();
}

void user::thread::exit() {
   asm volatile("svc %0" : : "i"(user::SystemCallId::THREAD_EXIT) : "memory");
   __builtin_unreachable();
}

int user::thread::send(int tid, const char* msg, int msglen, char* reply, int rplen) {
   int reply_size = 0;
   asm volatile("svc %6"
                : "=r"(reply_size)
                : "r"(tid), "r"(msg), "r"(msglen), "r"(reply), "r"(rplen),
                  "i"(user::SystemCallId::THREAD_SEND)
                : "memory");
   return reply_size;
}

int user::thread::receive(int* tid, char* msg, int msglen) {
   int recv_size = 0;
   asm volatile("svc %4"
                : "=r"(recv_size)
                : "r"(tid), "r"(msg), "r"(msglen),
                  "i"(user::SystemCallId::THREAD_RECEIVE)
                : "memory");
   return recv_size;
}

int user::thread::reply(int tid, const char* reply, int rplen) {
   int send_size = 0;
   asm volatile("svc %4"
                : "=r"(send_size)
                : "r"(tid), "r"(reply), "r"(rplen),
                  "i"(user::SystemCallId::THREAD_REPLY)
                : "memory");
   return send_size;
}
