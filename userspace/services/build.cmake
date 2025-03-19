include(${CMAKE_CURRENT_LIST_DIR}/marklin/build.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/ptmx/build.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/rtc/build.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/ttyS/build.cmake)

add_user_program(
   sbin/idle
   FILES "${CMAKE_CURRENT_LIST_DIR}/idle.cc"
   SYSTEM_COMPONENT
)

add_user_program(
   sbin/initd
   FILES    "${CMAKE_CURRENT_LIST_DIR}/initd.cc"
   DEFINES  INITD_MAIN
   SYSTEM_COMPONENT
   EXTRA_LIBS lua
)
