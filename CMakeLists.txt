cmake_minimum_required(VERSION 3.22)

################################################################################
# Define CMake options and set up toolchain
################################################################################

# Set the C++ standard and export compile_commands.json
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Include any helper functions we might declare
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/helpers.cmake)
# Grab any compilation option variables
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/options.cmake)

# Include FetchContent but let us do things manually
include(FetchContent)
if(${CMAKE_VERSION} VERSION_GREATER "3.30")
   cmake_policy(SET CMP0169 OLD)
endif()

################################################################################
# Setup the toolchain, order here matters!
# 1. We first try to detect tools
# 2. project() will set set default values
# 4. We then validate all the tools are the correct versions
################################################################################

try_detect_tools()
project(cs452-system)
check_tool_versions()
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

################################################################################
# Define some shared variables
################################################################################

# Gather the kernel library sources
file(GLOB KERNEL_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/tar/*.cc"
)

# Gather the kernel library sources
file(GLOB USER_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/__internal/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/tar/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/private/*.cc"
)

################################################################################
# Define our targets
################################################################################

add_executable(rtloader "")
add_executable(rtkernel "")

include(${CMAKE_CURRENT_SOURCE_DIR}/loader/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/kernel/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/lib/third-party/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/userspace/build.cmake)

add_custom_target(
   rtloader.img ALL
   COMMAND ${MY_OBJCOPY_EXEC_PATH} rtloader.elf -O binary --set-section-flags=.bss=alloc,load rtloader.img
   DEPENDS rtloader
   WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
   COMMENT "Dumping rtloader.elf into a binary image"
)

get_all_user_programs(INITRD_TARGETS)
list(APPEND INITRD_TARGETS rtkernel)

add_custom_target(
   initrd.tar ALL
   COMMAND tar -H ustar -cf initrd.tar rtkernel.elf bin/
   DEPENDS "${INITRD_TARGETS}"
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

opt_message("Ramdisk Targets:")
foreach(target IN LISTS INITRD_TARGETS)
   get_target_property(target_loc ${target} RUNTIME_OUTPUT_DIRECTORY)
   get_target_property(target_name ${target} OUTPUT_NAME)
   if(${target_loc} STREQUAL "target_loc-NOTFOUND" OR ${target_name} STREQUAL "target_name-NOTFOUND")
      opt_message("? ${target} ?")
   else()
      file(RELATIVE_PATH target_path "${CMAKE_BINARY_DIR}" "${target_loc}/${target_name}")
      opt_message("+ ${target_path}")
   endif()
endforeach()
