file(GLOB MARKLIND_SOURCE_FILES
   "${CMAKE_CURRENT_LIST_DIR}/*.cc"
)

add_user_program(
   sbin/marklind
   FILES ${MARKLIND_SOURCE_FILES}
   SYSTEM_COMPONENT
)
