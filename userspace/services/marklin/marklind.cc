#include "marklind.h"

#include <user/rpc.h>
#include <user/services.h>
#include <user/thread.h>

#include <charconv>
#include <cstdint>

#include "rpc_wrapper/interface.h"
#include "user/rpc.h"

using namespace user;
using namespace marklin;

static bool initilized = false;
static bool do_locate_train = false;
static uint8_t locate_train_id = 0;

void LocateTrainDone(Sensor sensor) {
   // Stop immediately
   cmd::set_train_speed(locate_train_id, 15);
   const track::Node* sensor_node = track::get_sensor_node(sensor);
   monitor::init_train_pos(locate_train_id, {sensor_node, 0});
   rpc::defer_reply<rpc_wrapper::marklin::LocateTrain>(rpc::server().sender_tid());
   do_locate_train = false;
   locate_train_id = 0;
   user::log("Train %d located at sensor %d\r\n", locate_train_id, static_cast<int>(sensor));
}

// Let the train run and hit a sensor to find where it is
static void Defer_LocateTrain(uint8_t train) {
   cmd::set_train_speed(train, 5);
   do_locate_train = true;
   locate_train_id = train;
}

void rpc_wrapper::marklin::Init() {
   // Init components, order matters
   track::init(track::Type::TrackA);
   cmd::init();
   sensor::init();

   // Make the loop on track
   cmd::set_switch(8, 'C');
   cmd::set_switch(9, 'S');
   cmd::set_switch(11, 'C');
   cmd::set_switch(14, 'S');
   cmd::set_switch(15, 'C');
   cmd::set_switch(16, 'S');
   cmd::set_switch(17, 'S');

   initilized = true;
   user::log("Marklin server is ready\r\n");
}

void rpc_wrapper::marklin::SetTrainSpeed(uint8_t train, uint8_t speed) {
   cmd::set_train_speed(train, speed);
}

// void ReverseTrain(uint8_t train) {}

void rpc_wrapper::marklin::SetSwitch(uint8_t sw, char direction) { cmd::set_switch(sw, direction); }

void rpc_wrapper::marklin::StopAtSensor(uint8_t train, uint8_t bank, uint8_t idx, int offset) {
   Sensor sensor = track::get_sensor(bank, idx);
   const track::Node* sensor_node = track::get_sensor_node(sensor);
   track::Pos stop_pos{sensor_node, offset};

   // Find the shortest path to the sensor
   std::vector<const track::Node*> path{};
   const monitor::TrainState& state = monitor::get_train_state(train);
   double dist = dijkstra(path, state.pos, stop_pos);

   // Update the switch direction on the path
   for (auto node : path) {
      if (node->type == track::NodeType::NODE_BRANCH) {
         if (node->curr_dir == track::SwDir::STRAIGHT) {
            cmd::set_switch(node->num, 'S');
         } else {
            cmd::set_switch(node->num, 'C');
         }
      }
   }

   monitor::set_stop_target(train, stop_pos);
}

void rpc_wrapper::marklin::StopAll() { cmd::stop_all(); }

void marklin::_::UpdateSensorData(sensor::Data sensor_data) {
   user::log("Sensor data updated\r\n");
   sensor::update_data(sensor_data);
   for (int i = 0; i < (int)marklin::Sensor::UNKNOWN; ++i) {
      marklin::Sensor sensor = static_cast<marklin::Sensor>(i);
      if (!sensor::is_sensor_triggered(sensor)) continue;

      user::log("Sensor %d triggered\r\n", i);
      if (do_locate_train) {
         LocateTrainDone(sensor);
      } else {
         monitor::train_clibration(54, sensor);
      }
   }
}

void main() {
   if (thread::argc() == 2) {
      // If there is 1 argument, run the server. The argument will be the
      // children's priority.
      int prio = NotifierPriority;
      auto arg1 = thread::argv(1);
      auto result = std::from_chars(arg1.data(), arg1.data() + arg1.size(), prio);
      if (result.ec == std::errc::invalid_argument) {
         throw std::invalid_argument{"marklind expects 1st argument to be an integer"};
      }
      user::log("Running 1 dummy sub-process with priority %d\r\n", prio);
      thread::args child_args{};
      thread::create(prio, user::thread::current_name(), child_args);

      // Start the server here
      rpc::server().add_handler<rpc_wrapper::marklin::Init>();
      rpc::server().add_handler<rpc_wrapper::marklin::SetTrainSpeed>();
      rpc::server().add_deferred<rpc_wrapper::marklin::LocateTrain, Defer_LocateTrain>();
      // rpc::server().add_handler<rpc_wrapper::marklin::ReverseTrain>();
      rpc::server().add_handler<rpc_wrapper::marklin::SetSwitch>();
      rpc::server().add_handler<rpc_wrapper::marklin::StopAtSensor>();
      rpc::server().add_handler<rpc_wrapper::marklin::StopAll>();
      rpc::server().add_handler<marklin::_::UpdateSensorData>();
      services::register_as("/dev/marklin");

      while (true) {
         if (initilized) monitor::update_train_pos(54);
         rpc::server().listen_once();
      }

   } else {
      // Otherwise, run the child process
      marklin::sensor_data_main();
   }
}
