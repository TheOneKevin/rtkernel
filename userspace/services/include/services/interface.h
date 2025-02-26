#pragma once

#include <core/constants.h>
#include <cxx/units.h>
#include <user/rpc.h>

//===----------------------------------------------------------------------===//
// initd
//===----------------------------------------------------------------------===//

user::rpc::server& initd_system_start();
tid_t GetNameServerTid();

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

int Getc(int ch);
int Putc(int ch, char c);

struct IodConfig {
   /// @brief TX or RX?
   bool is_tx = false;
   /// @brief Channel number (0 or 3?)
   int ch = -1;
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
