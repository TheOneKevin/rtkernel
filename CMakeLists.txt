project(cs452-system)
cmake_minimum_version(VERSION 3.22)

# Set the C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Export compile_commands.json for language server features
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Other settings below...

# Set up the compiler toolchain and compilation flags
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

# Define the bootloader target
add_executable(rtloader "")
include(${CMAKE_CURRENT_SOURCE_DIR}/loader/build.cmake)

# Gather the kernel library sources
file(GLOB KERNEL_LIB_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/kernel/*.cc"
)

# Define the kernel target
add_executable(rtkernel ${KERNEL_LIB_SOURCES})
set_target_properties(rtkernel PROPERTIES SUFFIX ".sys")
target_include_directories(
        cxkernel PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/lib"
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
include(${CMAKE_CURRENT_SOURCE_DIR}/core/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/platform/build.cmake)
