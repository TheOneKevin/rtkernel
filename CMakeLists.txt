cmake_minimum_required(VERSION 3.22)
project(cs452-system)

# Set the C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Export compile_commands.json for language server features
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Set to ON to enable logging
option(LOG_ENABLE OFF)

# Set up the compiler toolchain and compilation flags
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

if(LOG_ENABLE)
    add_compile_definitions(LOG_ENABLE)
endif()

# Define the bootloader target
add_executable(rtloader "")
set_target_properties(rtloader PROPERTIES SUFFIX ".elf")
include(${CMAKE_CURRENT_SOURCE_DIR}/loader/build.cmake)

# Gather the kernel library sources
file(GLOB KERNEL_LIB_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/kernel/*.cc"
)

# Build the user programs
include(${CMAKE_CURRENT_SOURCE_DIR}/userspace/build.cmake)

# Define the kernel target
# add_executable(rtkernel ${KERNEL_LIB_SOURCES})
# set_target_properties(rtkernel PROPERTIES SUFFIX ".elf")

# FIXME(kevin): Once we have a ramdisk, change rtloader -> rtkernel
target_include_directories(
    rtloader PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/lib"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
include(${CMAKE_CURRENT_SOURCE_DIR}/kernel/core/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/kernel/platform/build.cmake)

# Create the image file
add_custom_target(
    kernel8.img ALL
    COMMAND ${MY_OBJCOPY_EXEC_PATH} rtloader.elf -O binary kernel8.img
    DEPENDS rtloader
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
