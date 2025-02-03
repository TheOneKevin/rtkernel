cmake_minimum_required(VERSION 3.22)
project(cs452-system)

################################################################################
# Define CMake options and set up toolchain
################################################################################

# Set the C++ standard
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Export compile_commands.json for language server features
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Set to ON to enable logging
option(LOG_ENABLE ON)

# Set up the compiler toolchain and compilation flags
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

# Should we enable logging?
# if(LOG_ENABLE)
   
# endif()
add_compile_definitions(LOG_ENABLE)

# Indicate the library include path
set(LIBRARY_INCLUDE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/include")

# Gather the library sources
file(GLOB KERNEL_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/*.cc"
)

# Indicate the userspace include path
# FIXME(any): Change this according to the assignment to be submitted
set(USERSPACE_INCLUDE_PATH 
   "${CMAKE_CURRENT_SOURCE_DIR}/userspace/k2"
)

# Gather the userspace sources
# FIXME(any): Change this according to the assignment to be submitted
file(GLOB USERSPACE_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/userspace/k2/*.cc"
)

################################################################################
# Define our targets
################################################################################

add_executable(rtloader "")

include(${CMAKE_CURRENT_SOURCE_DIR}/loader/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/kernel/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/userspace/build.cmake)

# Create the image file
add_custom_target(
    kernel8.img ALL
    COMMAND ${MY_OBJCOPY_EXEC_PATH} rtloader.elf -O binary --set-section-flags=.bss=alloc,load kernel8.img
    DEPENDS rtloader
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
