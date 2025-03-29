#include <errno.h>
#include <user/services.h>

#include <cassert>
#include <cstdio>

#include "user/thread.h"
using namespace user;

static char test_payload[] = "Hello world! This is some testing data.";

void main() {
   if (thread::argc() == 1) {
      int tty_fd = services::posix_openpt(0);
      auto pts_path = services::ptsname(tty_fd);
      std::printf("Master created: %s\r\n", pts_path.c_str());
      thread::args args{};
      args.putarg(pts_path.c_str());
      auto slave = thread::create(12, thread::current_name(), args);
      auto tty_fp = services::fdopen(tty_fd, "rw");
      assert(tty_fp != nullptr);
      std::printf("Let's try writing something\r\n");
      char* c = &test_payload[0];
      while (*c != 0) putc(*(c++), tty_fp);
      putc(0, tty_fp);
      std::fflush(tty_fp);
      assert(errno == 0);
      std::printf("Now let's try reading\r\n");
      while (int c = std::getc(tty_fp)) {
         if (c > 0) {
            std::printf("%c", c);
            std::fflush(stdout);
         } else {
            user:services::delay(1_ticks);
         }
      }
      std::printf("\r\n");
      std::printf("Waiting for slave to exit now\r\n");
      thread::wait_for(slave);
   } else if (thread::argc() == 2) {
      std::string pts_path{thread::argv(1)};
      std::printf("Slave got pts: %s\r\n", pts_path.c_str());
      auto pts_fp = fopen(pts_path.c_str(), "rw");
      assert(pts_fp != nullptr);
      std::printf("Now let's read from it\r\n");
      while (char c = std::getc(pts_fp)) {
         std::printf("%c", c);
         std::fflush(stdout);
      }
      std::printf("\r\n");
      std::printf("Slave is writing something\r\n");
      char* c = &test_payload[0];
      while (*c != 0) putc(*(c++), pts_fp);
      putc(0, pts_fp);
      std::fflush(pts_fp);
      assert(errno == 0);
   } else {
      std::printf("die\r\n");
   }
}
