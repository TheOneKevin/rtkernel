#pragma once

#include <core/constants.h>
#include <cxx/units.h>
#include <user/rpc.h>

#include "user/syscalls.h"

struct TaskName {
   char name[32];
};

constexpr int ServerPriority = 3;
constexpr int NotifierPriority = 1;
constexpr int IdlePriority = 31;

constexpr TaskName ClockServerName = TaskName{"clockd"};
constexpr TaskName IOServerName = TaskName{"iod"};

//===----------------------------------------------------------------------===//
// initd
//===----------------------------------------------------------------------===//

struct InitOptions {
   bool clock_server;
   bool io_server;
   bool idle;
};

tid_t GetNameServerTid();
user::rpc::server& initd_system_start(InitOptions options = {true, true, true});

//===----------------------------------------------------------------------===//
// nsd
//===----------------------------------------------------------------------===//

int RegisterAs(TaskName name);
tid_t WhoIs(TaskName name);

//===----------------------------------------------------------------------===//
// clockd/clocknotifyd
//===----------------------------------------------------------------------===//

int Time();
int Delay(int ticks);
int DelayUntil(int ticks);
int UpdateTime(int new_time);

//===----------------------------------------------------------------------===//
// iod/ionotifyd
//===----------------------------------------------------------------------===//

constexpr int CONSOLE = 0;
constexpr int MARKLIN = 3;

int Getc(int ch);
int Putc(int ch, char c);

// Used only for debug and get marklin sensor data
int GetcTimeout(int ch, int timeout);

struct IodConfig {
   enum class Type { TtlNotifier, Rx, Tx, Invalid };
   Type type = Type::Invalid;
   union {
      int ch;
      tid_t clockd;
   };
};

IodConfig GetIodConfig();

/**
 * @brief This is a special (overloaded) function called by `ionotifyd`.
 *
 * - If the notifier is an RX notifier, it will notify the server (through `data`)
 *   of the character that was just recieved.
 *
 * - If the notifier is a TX notifier, it will notify the server when it is
 *   ready to transmit another character. It expects to be unblocked by the
 *   server and the character to transmit be returned.
 *
 * @param data Character to RX. Ignored if TX.
 * @returns Character to TX. Ignored if RX.
 */
char IodNotify(char data);
