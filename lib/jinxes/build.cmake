file(GLOB JINXES_LIB_SOURCES
   "${CMAKE_CURRENT_LIST_DIR}/*.cc"
)
add_library(jinxes STATIC ${JINXES_LIB_SOURCES})
target_compile_definitions(
   jinxes PRIVATE
   USERSPACE
   USERSPACE_LIBRARY
   ${USER_COMPILE_DEFINITIONS}
)
target_link_options(jinxes PRIVATE ${STANDARD_LINKER_FLAGS})
target_compile_options(jinxes PRIVATE ${USER_CXX_FLAGS})
target_link_libraries(jinxes user)
