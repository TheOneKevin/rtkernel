#pragma once

#include <jinxes/components.h>

class SensorOverlay : public jinxes::Component {
public:
   SensorOverlay(jinxes::App& app);
   void reset();
   void highlight_sensor(char bank, int sensor, int fg, int bg);
   void highlight_switch(int id, int fg, int bg);

private:
   void highlight(const unsigned char* coords, int fg, int bg);
};
