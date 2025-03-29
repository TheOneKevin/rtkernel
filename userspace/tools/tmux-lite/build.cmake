add_user_program(
   bin/tmux-lite
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/main.cc"
   "${CMAKE_CURRENT_LIST_DIR}/tmux.cc"
   EXTRA_LIBS jinxes
)
