#pragma once

#include "services/interface.h"

//===----------------------------------------------------------------------===//
// display
//===----------------------------------------------------------------------===//

struct DisplayPayload {
   char buffer[128];
};

constexpr TaskName DisplayName{"display"};

int NotifyDisplay(DisplayPayload message);

//===----------------------------------------------------------------------===//
// train_ctrl
//===----------------------------------------------------------------------===//

constexpr TaskName TrainCtrlName{"train_ctrl"};

int SetTrainSpeed(uint8_t train, uint8_t speed);
int ReverseTrain(uint8_t train);
int SetSwitch(uint8_t sw, char direction);
int Stop();
