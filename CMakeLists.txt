cmake_minimum_required(VERSION 3.22)
project(cs452-system)

################################################################################
# Define CMake options and set up toolchain
################################################################################

# Set the C++ standard and export compile_commands.json
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Grab any compilation option variables
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/options.cmake)

# Set up the compiler toolchain and compilation flags
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

################################################################################
# Define our targets
################################################################################

# Gather the kernel library sources
file(GLOB KERNEL_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/tar/*.cc"
)

add_executable(rtloader "")
add_executable(rtkernel "")

include(${CMAKE_CURRENT_SOURCE_DIR}/loader/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/kernel/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/userspace/build.cmake)

add_custom_target(
   rtloader.img ALL
   COMMAND ${MY_OBJCOPY_EXEC_PATH} rtloader.elf -O binary --set-section-flags=.bss=alloc,load rtloader.img
   DEPENDS rtloader
   WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
   COMMENT "Dumping rtloader.elf into a binary image"
)

add_custom_target(
   initrd.tar ALL
   COMMAND tar -H ustar -cf initrd.tar rtkernel.elf
   DEPENDS rtkernel
   WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
   COMMENT "Building the initial ramdisk"
)

add_custom_target(
   kernel8.img ALL
   COMMAND cat rtloader.img initrd.tar > kernel8.img
   DEPENDS initrd.tar rtloader.img
   WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
   COMMENT "Building the final image"
)
