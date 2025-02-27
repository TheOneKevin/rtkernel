#pragma once

#include "services/interface.h"

//===----------------------------------------------------------------------===//
// display
//===----------------------------------------------------------------------===//

enum class DisplayType { IdleTime, Uptime, Prompt, Result, Switch, Sensor };

struct DisplayEvent {
   DisplayType type;
   union {
      char console[128];
      struct {
         uint8_t curr_bank;
         uint16_t data;
      } sensor;
   };
};

// constexpr RpcString DisplayName{"display"};

int NotifyDisplay(DisplayEvent message);

//===----------------------------------------------------------------------===//
// train_ctrl
//===----------------------------------------------------------------------===//

// constexpr RpcString TrainCtrlName{"train_ctrl"};

int SetTrainSpeed(uint8_t train, uint8_t speed);
int ReverseTrain(uint8_t train);
int SetSwitch(uint8_t sw, char direction);
int Stop();
