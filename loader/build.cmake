# Define the bootloader target
set_target_properties(rtloader PROPERTIES SUFFIX ".elf")

# Add all sources and set the target sources too
set(SOURCES "")
file(GLOB SOURCES
   # Include the standard libraries
   ${KERNEL_LIB_SOURCES}
   # Add the loader code
   "${CMAKE_CURRENT_LIST_DIR}/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/start.S"
   # Cherrypick specific files to add
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/cxxabi.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/platform/uart.cc"
   # FIXME(): Remove this once all of legacy platform is gone
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/platform/legacy_platform.cc"
)
target_sources(rtloader PRIVATE ${SOURCES})

# Manually set the language + flags for the assembly file
set_source_files_properties(
   "${CMAKE_CURRENT_LIST_DIR}/start.S"
   PROPERTIES
   LANGUAGE ASM
)

# Update target include paths
target_include_directories(
   rtloader PRIVATE
   "${CMAKE_CURRENT_SOURCE_DIR}/lib"
   "${CMAKE_CURRENT_SOURCE_DIR}/loader/"
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include"
)

# Set compile and linker flags
target_link_options(
   rtloader PRIVATE
   ${STANDARD_LINKER_FLAGS}
   LINKER:-T${CMAKE_CURRENT_LIST_DIR}/linker.ld
)
target_compile_options(
   rtloader PRIVATE
   $<$<COMPILE_LANGUAGE:CXX>:${KERNEL_CXX_FLAGS}>
   -mno-unaligned-access -mstrict-align -mgeneral-regs-only
)
target_compile_definitions(
   rtloader
   PRIVATE LOADER
   PRIVATE LOADER_LOGMASK=${LOADER_LOGMASK}
   PRIVATE DEFAULT_BOOTARGS="${DEFAULT_BOOTARGS}"
)
