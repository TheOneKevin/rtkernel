add_user_program(
   tests/marklinctl
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/initd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/../../services/initd.cc"
   "${CMAKE_CURRENT_LIST_DIR}/../../services/abi.cc"
)

add_user_program(
   tests/marklinctl_client
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/marklinctl.cc"
)
