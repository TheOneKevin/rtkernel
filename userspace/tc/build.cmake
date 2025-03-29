add_user_program(
   bin/tc
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/main.cc"
   "${CMAKE_CURRENT_LIST_DIR}/tc.cc"
   "${CMAKE_CURRENT_LIST_DIR}/components.cc"
   "${CMAKE_CURRENT_LIST_DIR}/ui_objects.cc"
   EXTRA_LIBS jinxes
)
