#pragma once

#include "services/interface.h"

constexpr TaskName DisplayName{"display"};
constexpr TaskName TrainCtrlName{"train_ctrl"};

//===----------------------------------------------------------------------===//
// display
//===----------------------------------------------------------------------===//

struct DisplayPayload {
   char buffer[128];
};

int NotifyDisplay(DisplayPayload payload);

//===----------------------------------------------------------------------===//
// train_ctrl
//===----------------------------------------------------------------------===//

int SetTrainSpeed(uint8_t train, uint8_t speed);
int ReverseTrain(uint8_t train);
int SetSwitch(uint8_t sw, char direction);
int Stop();
