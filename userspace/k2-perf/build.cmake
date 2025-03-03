add_user_program(
   k2-perf/initd
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/initd.cc"
)

add_user_program(
   k2-perf/sender
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/sender.cc"
)

add_user_program(
   k2-perf/receiver
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/receiver.cc"
)
