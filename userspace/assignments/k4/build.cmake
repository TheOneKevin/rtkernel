add_user_program(
   k4/initd
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/initd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/../services/initd.cc"
)

add_user_program(
   k4/display
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/display.cc"
)

add_user_program(
   k4/time
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/time.cc"
)

add_user_program(
   k4/console
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/console.cc"
)

add_user_program(
   k4/train_sensor
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/train_sensor.cc"
)

add_user_program(
   k4/train_ctrl
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/train_ctrl.cc"
)

add_user_program(
   k4/idle
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/idle.cc"
)
