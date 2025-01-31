cmake_minimum_required(VERSION 3.22)
project(cs452-system)

################################################################################
# Define CMake options and set up toolchain
################################################################################

# Set the C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Export compile_commands.json for language server features
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Set to ON to enable logging
option(LOG_ENABLE OFF)

# Set up the compiler toolchain and compilation flags
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

# Should we enable logging?
if(LOG_ENABLE)
   add_compile_definitions(LOG_ENABLE)
endif()

# Gather the kernel library sources
file(GLOB KERNEL_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/tar/*.cc"
)

################################################################################
# Define our targets
################################################################################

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
