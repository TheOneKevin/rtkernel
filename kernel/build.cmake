# Add all sources and then update the target sources
set(SOURCES "")
file(GLOB SOURCES
   # Include the standard libraries
   ${KERNEL_LIB_SOURCES}
   # Include the userspace sources
   ${USERSPACE_SOURCES}
   # Add the kernel code
   "${CMAKE_CURRENT_LIST_DIR}/core/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/platform/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/platform/exception_asm.S"
)
# FIXME(kevin): Once we have a ramdisk, change rtloader -> rtkernel
target_sources(rtloader PRIVATE ${SOURCES})

# Manually set the language + flags for the assembly file
set_source_files_properties(
   "${CMAKE_CURRENT_LIST_DIR}/platform/exception_asm.S"
   PROPERTIES
   LANGUAGE ASM
)

# Update target include paths
# FIXME(kevin): Once we have a ramdisk, change rtloader -> rtkernel
target_include_directories(
   rtloader PRIVATE
   ${LIBRARY_INCLUDE_PATH}
   ${USERSPACE_INCLUDE_PATH}
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include"
)
