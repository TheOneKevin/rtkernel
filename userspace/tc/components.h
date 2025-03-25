#pragma once

#include <jinxes/components.h>
#include "rpc_wrapper/interface.h"

class Overlay : public jinxes::Component {
public:
   Overlay(jinxes::App& app);

protected:
   void clear_fb();
};

class TrackLabelOverlay final : public Overlay {
public:
   TrackLabelOverlay(jinxes::App& app);
   void reset() { show_sensors_ = show_exits_ = show_switches_ = false; }
   void show_sensors() { show_sensors_ = true, show_exits_ = show_switches_ = false; }
   void show_switches() { show_switches_ = true, show_exits_ = show_sensors_ = false; }
   void show_exits() { show_exits_ = true, show_switches_ = show_sensors_ = false; }
   void render() override;

private:
   std::unique_ptr<jinxes::Label> add_label(const char* buf, int width, unsigned bg);

private:
   std::vector<std::unique_ptr<jinxes::Label>> sensor_labels;
   std::vector<std::unique_ptr<jinxes::Label>> switch_labels;
   std::vector<std::unique_ptr<jinxes::Label>> end_labels;
   bool show_sensors_, show_switches_, show_exits_;
};

class SwitchOverlay final : public Overlay {
public:
   SwitchOverlay(jinxes::App& app, jinxes::Component& track);
   void render() override;
   void on_switch_change(rpc_wrapper::marklin::SwitchState);

private:
   std::unique_ptr<jinxes::Label> add_label(const char* buf, int width);

private:
   std::vector<std::unique_ptr<jinxes::Label>> switch_labels;
   jinxes::Component& track;
};

class SensorOverlay : public Overlay {
public:
   SensorOverlay(jinxes::App& app);
   void reset() { clear_fb(); }
   void highlight_sensor(char bank, int sensor, int fg, int bg);
   void highlight_switch(int id, int fg, int bg);

private:
   void highlight(const unsigned char* coords, int fg, int bg);
};
