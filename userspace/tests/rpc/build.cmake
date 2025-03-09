add_user_program(
   tests/rpc
   FILES "${CMAKE_CURRENT_LIST_DIR}/main.cc"
   DEFINES USE_BLOCKING_IO
   SYSTEM_COMPONENT
)
