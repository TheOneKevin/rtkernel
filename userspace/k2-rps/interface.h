#pragma once

#include <cxx/__internal/macros.h>

#include "services/interface.h"
#include "user/syscalls.h"

constexpr TaskName RpsServerName{"rps_server"};

#define PLAY_LIST_MACRO(F) \
   F(ROCK)                 \
   F(PAPER)                \
   F(SCISSORS)
DECLARE_ENUM(Play, PLAY_LIST_MACRO, uint32_t);
DECLARE_STRING_TABLE(Play, event_names, PLAY_LIST_MACRO);

#define RESULT_LIST_MACRO(F) \
   F(WIN)                    \
   F(LOSE)                   \
   F(TIE)
DECLARE_ENUM(Result, RESULT_LIST_MACRO, uint32_t);
DECLARE_STRING_TABLE(Result, result_names, RESULT_LIST_MACRO);

//===----------------------------------------------------------------------===//
// server
//===----------------------------------------------------------------------===//

enum class RTcode {
   OK,
   GAME_NOT_STARTED,
   PLAYER_NOT_IN_GAME,
   EXIT,
};

struct RT {
   bool is_rtcode;
   union {
      RTcode rtcode;
      struct {
         Play self;
         Play opponent;
         Result result;
      } round_result;
   };
};

RT RegisterToGame(tid_t tid);
RT ClientPlay(tid_t tid, Play play);
RT ClientExit(tid_t tid);
