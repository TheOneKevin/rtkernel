# Add all sources and set the target sources too
set(SOURCES "")
file(GLOB SOURCES
   # Include the standard libraries
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/libkernel/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/cxx/*.cc"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/elf/*.cc"
   # FIXME(frank): Remove this after K1
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/user/*.cc"
   # Add the loader code
   "${CMAKE_CURRENT_LIST_DIR}/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/start.S"
   # Cherrypick specific files to add
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/platform/init.cc"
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
   "${CMAKE_CURRENT_SOURCE_DIR}/lib/include"
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include"
   "${CMAKE_CURRENT_SOURCE_DIR}/loader/include"
   "${CMAKE_CURRENT_SOURCE_DIR}/user/include"
)

# Set compile and linker flags
target_link_options(
   rtloader PRIVATE
   ${STANDARD_LINKER_FLAGS}
   LINKER:-T${CMAKE_CURRENT_LIST_DIR}/linker.ld
)
target_compile_options(
   rtloader PRIVATE
   $<$<COMPILE_LANGUAGE:CXX>:${STANDARD_CXX_FLAGS}>
)
