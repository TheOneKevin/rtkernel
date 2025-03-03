add_user_program(
   k2-rps/initd
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/initd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/../services/initd.cc"
)

add_user_program(
   k2-rps/server
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/server.cc"
)

add_user_program(
   k2-rps/client1
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/client1.cc"
)

add_user_program(
   k2-rps/client2
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/client2.cc"
)

add_user_program(
   k2-rps/client3
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/client3.cc"
)
