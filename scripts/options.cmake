################################################################################
# Kernel compilation option parsing
################################################################################

message(STATUS "Kernel compilation options")

if(ENABLE_KERNEL_LOGS)
   list(APPEND KERNEL_COMPILE_DEFINITIONS ENABLE_KERNEL_LOGS)
   opt_message("Compiling with kernel logging ENABLED")
else()
   opt_message("Compiling with kernel logging DISABLED")
endif()

if(ENABLE_KERNEL_ASSERTS)
   list(APPEND KERNEL_COMPILE_DEFINITIONS ENABLE_KERNEL_ASSERTS)
   opt_message("Compiling with kernel assertions ENABLED")
else()
   opt_message("Compiling with kernel assertions DISABLED")
endif()

if(ENABLE_KERNEL_O3)
   set(KOPTLEVEL "-O3")
endif()
if(NOT KOPTLEVEL MATCHES "^-O(0|1|2|3|g|s)$")
   message(FATAL_ERROR "Invalid value KOPTLEVEL = ${KOPTLEVEL}")
endif()
opt_message("Kernel optimization level: ${KOPTLEVEL}")
list(APPEND KERNEL_EXTRA_COMPILE_FLAGS ${KOPTLEVEL})

if(CACHEMODE STREQUAL "nocache")
   add_compile_definitions(DISABLE_I_CACHE)
   add_compile_definitions(DISABLE_D_CACHE)
   opt_message("Building with no cache enabled")
elseif(CACHEMODE STREQUAL "icache")
   add_compile_definitions(DISABLE_D_CACHE)
   opt_message("Building with only I cache enabled")
elseif(CACHEMODE STREQUAL "dcache")
   add_compile_definitions(DISABLE_I_CACHE)
   opt_message("Building with only D cache enabled")
elseif(CACHEMODE STREQUAL "bcache")
   opt_message("Building with both I&D cache enabled")
else()
   message(FATAL_ERROR "Invalid cache mode: ${CACHEMODE}")
endif()

if(NOT LOADER_LOGMASK MATCHES "^[0-9]+$")
   message(FATAL_ERROR "Expected number for LOADER_LOGMASK, got '${LOADER_LOGMASK}'")
endif()
opt_message("Default bootargs='${DEFAULT_BOOTARGS}'")

################################################################################
# User compilation option parsing
################################################################################

message(STATUS "User program compilation options")

if(ENABLE_USER_LOGS)
   list(APPEND USER_COMPILE_DEFINITIONS ENABLE_USER_LOGS)
   opt_message("Compiling with userspace logging ENABLED")
else()
   opt_message("Compiling with userspace logging DISABLED")
endif()

if(NOT UOPTLEVEL MATCHES "^-O(0|1|2|3|g|s)$")
   message(FATAL_ERROR "Invalid value UOPTLEVEL = ${UOPTLEVEL}")
endif()
opt_message("User optimization level: ${UOPTLEVEL}")
list(APPEND USER_EXTRA_COMPILE_FLAGS ${UOPTLEVEL})

################################################################################
# Global compilation option parsing
################################################################################

message(STATUS "Global compilation options")

if(ENABLE_DEBUG)
   list(APPEND GLOBAL_COMPILE_FLAGS -g -gdwarf-4)
   opt_message("Compiling with debug symbols ENABLED and NDEBUG not defined")
else()
   add_compile_definitions(NDEBUG)
   opt_message("Compiling with debug symbols DISABLED and NDEBUG defined")
endif()

if(ENABLE_LTO)
   list(APPEND GLOBAL_COMPILE_FLAGS -flto)
   opt_message("Compiling with LTO (Link-Time Optimization) ENABLED")
else()
   opt_message("Compiling with LTO (Link-Time Optimization) DISABLED")
endif()

if(ENABLE_UART3_DEBUG)
   add_compile_definitions(ENABLE_UART3_DEBUG)
   opt_message("Compiling with UART3 as debug output")
else()
   opt_message("Compiling with UART3 as Marklin COM port")
endif()

if(ENABLE_QEMU)
   set(ENABLE_UART3_CTS OFF)
   opt_message("Compiling with QEMU support")
else()
   set(ENABLE_UART3_CTS ON)
   opt_message("Compiling with baremetal support")
endif()

if(ENABLE_UART3_CTS)
   opt_message("Compiling with UART3 CTS state machine support")
else()
   opt_message("Compiling without UART3 CTS")
endif()

if(ENABLE_VAR_LOG)
   opt_message("Enabling /var/log for logging")
   list(APPEND USER_EXTRA_COMPILE_FLAGS -DENABLE_VAR_LOG)
else()
   opt_message("Disabled /var/log")
endif()

if(ENABLE_CLANG_OVERRIDE)
   opt_message("Compiling with custom Clang compiler")
   info_message("clang++: ${CMAKE_CXX_COMPILER}")
   info_message("clang: ${CMAKE_C_COMPILER}")
else()
   opt_message("Will search for Clang compiler")
endif()
