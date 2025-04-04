cmake_minimum_required(VERSION 3.22)

################################################################################
# Define CMake options
################################################################################

# Kernel boolean options
option(ENABLE_KERNEL_LOGS "Enable logging messages in the kernel" ON)
option(ENABLE_KERNEL_ASSERTS "Enable kernel asserts" ON)
option(ENABLE_KERNEL_O3 "Enable -O3 optimization for the kernel only. Overrides KOPTLEVEL" ON)

# Kernel string options
set(KOPTLEVEL "-O0" CACHE STRING "Set optimization level. Valid options: -O0/1/2/3/g/s")
set(CACHEMODE "bcache" CACHE STRING "Enables CPU caches. Choose between nocache, icache, dcache, bcache")
set(DEFAULT_BOOTARGS "init=sbin/initd logmask=7" CACHE STRING "Define default bootargs for the loader to parse.")
set(LOADER_LOGMASK "7" CACHE STRING "Define an 8-bit integer in base-10 representing the logmask for the loader before bootargs are parsed.")

# Userspace boolean options
option(ENABLE_USER_LOGS "Enable logging messages in the userspace" ON)

# Userspace string options
set(UOPTLEVEL "-O3" CACHE STRING "Set optimization level. Valid options: -O0/1/2/3/g/s")
option(ENABLE_VAR_LOG "Redirect logging output to /var/log." ON)

# Global boolean options
option(ENABLE_LTO "Enable inter-module optimization globally." ON)
option(ENABLE_DEBUG "When off, defines NDEBUG. When on, emits debug symbols." OFF)
option(ENABLE_UART3_DEBUG "When on, uses UART3 for debug output. Same port config as UART1." OFF)
option(ENABLE_QEMU "Enable a special build with Qemu support" OFF)
option(ENABLE_UART3_CTS "Enable CTS control flow support for UART3" ON)
option(ENABLE_CLANG_OVERRIDE "When on, does not attempt to search for Clang version." OFF)

# Global string options
set(MY_OBJCOPY_EXEC_PATH "" CACHE STRING "Define custom LLVM Objcopy command if CMake cannot find one.")
set(MY_LINKER_OVERRIDE "" CACHE STRING "Override with a custom Clang binary to use as linker.")

################################################################################
# Define some global variables
################################################################################

# Gather the kernel library sources
file(GLOB KERNEL_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/tar/*.cc"
)

set(GLOBAL_COMPILE_FLAGS)
set(KERNEL_COMPILE_DEFINITIONS)
set(USER_COMPILE_DEFINITIONS)
set(KERNEL_EXTRA_COMPILE_FLAGS)
set(USER_EXTRA_COMPILE_FLAGS)
set(USERLIB_EXTRA_COMPILE_FLAGS -O3)

set(INIT_SCRIPT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/userspace/services/init.lua)
set(SYSROOT_PATH ${CMAKE_CURRENT_BINARY_DIR}/sysroot/)

################################################################################
# Parse CMake options and set up toolchain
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
# Define our targets
################################################################################

add_executable(rtloader "")
add_executable(rtkernel "")
target_compile_definitions(rtloader PRIVATE ${KERNEL_COMPILE_DEFINITIONS})
target_compile_definitions(rtkernel PRIVATE ${KERNEL_COMPILE_DEFINITIONS})

include(${CMAKE_CURRENT_SOURCE_DIR}/loader/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/kernel/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/lib/build.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/userspace/build.cmake)

add_custom_target(
   rtloader.img ALL
   COMMAND ${MY_OBJCOPY_EXEC_PATH} rtloader.elf -O binary --set-section-flags=.bss=alloc,load rtloader.img
   DEPENDS rtloader
   WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
   COMMENT "Dumping rtloader.elf into a binary image"
)

get_all_user_programs(INITRD_TARGETS)

opt_message("Ramdisk Targets:")
foreach(target IN LISTS INITRD_TARGETS)
   get_target_property(target_loc ${target} RUNTIME_OUTPUT_DIRECTORY)
   get_target_property(target_name ${target} OUTPUT_NAME)
   if(${target_loc} STREQUAL "target_loc-NOTFOUND" OR ${target_name} STREQUAL "target_name-NOTFOUND")
      info_message("? ${target} ?")
   else()
      file(RELATIVE_PATH target_path "${SYSROOT_PATH}" "${target_loc}/${target_name}")
      info_message("+ ${target_path}")
   endif()
endforeach()

list(APPEND INITRD_TARGETS rtkernel rtloader)
add_custom_target(
   kernel8.img ALL
   COMMAND ${CMAKE_COMMAND} -E copy_if_different
           ${INIT_SCRIPT_PATH}
           ${SYSROOT_PATH}/etc/init.lua
   COMMAND ${CMAKE_COMMAND} -E copy_directory
           ${CMAKE_CURRENT_SOURCE_DIR}/userspace/tclua
           ${SYSROOT_PATH}/tclua
   COMMAND ${CMAKE_COMMAND} -E copy_if_different
           ${CMAKE_CURRENT_BINARY_DIR}/rtkernel.elf
           ${SYSROOT_PATH}/boot/rtkernel.elf
   COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make_initrd.py
           ${CMAKE_CURRENT_BINARY_DIR}/initrd.tar ${SYSROOT_PATH}
   COMMAND cat rtloader.img initrd.tar > kernel8.img
   DEPENDS "${INITRD_TARGETS}"
   WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
   COMMENT "Building the final image"
)
