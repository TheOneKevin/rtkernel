include(${CMAKE_CURRENT_LIST_DIR}/dev/ttyS/build.cmake)

add_user_program(
   system/clockd
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/clockd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/abi.cc"
)

add_user_program(
   system/clocknotifyd
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/clocknotifyd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/abi.cc"
)

add_user_program(
   system/idle
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/idle.cc"
   "${CMAKE_CURRENT_LIST_DIR}/abi.cc"
)
