# Define the kernel target
set_target_properties(rtkernel PROPERTIES SUFFIX ".elf")

# Add all sources and then update the target sources
set(SOURCES "")
file(GLOB SOURCES
   # Include the standard libraries
   ${KERNEL_LIB_SOURCES}
   # Add the kernel code
   "${CMAKE_CURRENT_LIST_DIR}/cxxabi.cc"
   "${CMAKE_CURRENT_LIST_DIR}/platform/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/core/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/platform/vectors.S"
)
target_sources(rtkernel PRIVATE ${SOURCES})

# Manually set the language + flags for the assembly file
set_source_files_properties(
   "${CMAKE_CURRENT_LIST_DIR}/platform/vectors.S"
   PROPERTIES
   LANGUAGE ASM
)

# Update target include paths
target_include_directories(
   rtkernel PRIVATE
   "${CMAKE_CURRENT_SOURCE_DIR}/lib"
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include"
)

# Set compile and linker flags
target_link_options(
   rtkernel PRIVATE
   ${STANDARD_LINKER_FLAGS}
   LINKER:-T${CMAKE_CURRENT_LIST_DIR}/linker.ld
)
target_compile_options(
   rtkernel PRIVATE
   $<$<COMPILE_LANGUAGE:CXX>:${KERNEL_CXX_FLAGS}>
   -mgeneral-regs-only
)
