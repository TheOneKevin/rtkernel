# Add all sources and then update the target sources
set(SOURCES "")
file(GLOB SOURCES
   "${CMAKE_CURRENT_LIST_DIR}/*.cc"
   "${CMAKE_CURRENT_LIST_DIR}/exception_asm.S"
)
target_sources(rtloader PRIVATE ${SOURCES})

# Manually set the language + flags for the assembly file
set_source_files_properties(
   "${CMAKE_CURRENT_LIST_DIR}/exception_asm.S"
   PROPERTIES
   LANGUAGE ASM
)
