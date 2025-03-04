add_user_program(
   system/iod
   FILES "${CMAKE_CURRENT_LIST_DIR}/iod.cc"
)

add_user_program(
   system/ionotifyd
   FILES "${CMAKE_CURRENT_LIST_DIR}/ionotifyd.cc"
)

add_user_program(
   system/clockd
   FILES "${CMAKE_CURRENT_LIST_DIR}/clockd.cc"
)

add_user_program(
   system/clocknotifyd
   FILES "${CMAKE_CURRENT_LIST_DIR}/clocknotifyd.cc"
)

add_user_program(
   system/nsd
   FILES "${CMAKE_CURRENT_LIST_DIR}/nsd.cc"
)

add_user_program(
   system/idled
   FILES "${CMAKE_CURRENT_LIST_DIR}/idled.cc"
)
