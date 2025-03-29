include(${CMAKE_CURRENT_LIST_DIR}/third-party/build.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/jinxes/build.cmake)

# Define the base userspace library sources (libuser.a)
file(GLOB USER_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/__internal/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/tar/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/private/*.cc"
)
list(REMOVE_ITEM USER_LIB_SOURCES "${CMAKE_CURRENT_LIST_DIR}/user/_service_abi.cc")
list(REMOVE_ITEM USER_LIB_SOURCES "${CMAKE_CURRENT_LIST_DIR}/user/_user_abi.cc")
add_library(user STATIC ${USER_LIB_SOURCES})
target_include_directories(
   user PUBLIC
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include/"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib"
   "${CMAKE_CURRENT_SOURCE_DIR}/userspace/services/include/"
)
target_compile_definitions(
   user PRIVATE
   USERSPACE
   USERSPACE_LIBRARY
   ${USER_COMPILE_DEFINITIONS}
)
target_link_options(user PRIVATE ${STANDARD_LINKER_FLAGS})
target_compile_options(user PRIVATE ${USER_CXX_FLAGS})
target_link_libraries(user mimalloc cxx unwind)
