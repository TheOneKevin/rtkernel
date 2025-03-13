add_user_program(
   k3/initd
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/initd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/../services/initd.cc"
)

add_user_program(
   k3/task
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/task.cc"
)

add_user_program(
   k3/idle
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/idle.cc"
)
