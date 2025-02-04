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
option(LOG_ENABLE "Enable logging in the kernel" OFF)
option(VARIANT "Choose between k2-rpc and k2-perf")
option(CACHEMODE "Choose between nocache, icache, dcache, bcache" "bcache")
option(OPT_ENABLE "Enable -O3 optimzation" OFF)

# Set up the compiler toolchain and compilation flags
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/toolchain.cmake)

# Should we enable logging?
if(LOG_ENABLE)
   message(STATUS "Building with logging enabled")
   add_compile_definitions(LOG_ENABLE)
else()
   message(STATUS "Building with logging disabled")
endif()

# Check the caching mode
if(CACHEMODE STREQUAL "nocache")
   message(STATUS "Building with no cache enabled")
   add_compile_definitions(DISABLE_I_CACHE)
   add_compile_definitions(DISABLE_D_CACHE)
elseif(CACHEMODE STREQUAL "icache")
   message(STATUS "Building with only I cache enabled")
   add_compile_definitions(DISABLE_D_CACHE)
elseif(CACHEMODE STREQUAL "dcache")
   message(STATUS "Building with only D cache enabled")
   add_compile_definitions(DISABLE_I_CACHE)
else()
   message(STATUS "Building with both I&D cache enabled")
endif()

# Indicate the library include path
set(LIBRARY_INCLUDE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/include")

# Gather the library sources
file(GLOB KERNEL_LIB_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/*.cc"
)

# Indicate the userspace include path
message(STATUS "The variant being built is ${VARIANT}")
set(USERSPACE_INCLUDE_PATH 
   "${CMAKE_CURRENT_SOURCE_DIR}/userspace/${VARIANT}"
)
# Gather the userspace sources
file(GLOB USERSPACE_SOURCES
   "${CMAKE_CURRENT_SOURCE_DIR}/userspace/${VARIANT}/*.cc"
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
