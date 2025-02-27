#pragma once

#include <core/constants.h>
#include <cxx/units.h>
#include <user/rpc.h>

#include "user/syscalls.h"

constexpr int ServerPriority = 4;
constexpr int NotifierPriority = 1;
constexpr int IdlePriority = 16;

//===----------------------------------------------------------------------===//
// initd
//===----------------------------------------------------------------------===//

tid_t GetNameServerTid();
user::rpc::server& initd_system_start(bool create_idle = true);

//===----------------------------------------------------------------------===//
// nsd
//===----------------------------------------------------------------------===//

struct TaskName {
   char name[32];
};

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

// Used by debug program only!
int GetcTimeout(int ch, int timeout);

struct IodConfig {
   enum class Type { TtlNotifier, Rx, Tx };
   Type type;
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
