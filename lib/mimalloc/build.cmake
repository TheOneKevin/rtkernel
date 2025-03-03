lib_message("Cloning the mimalloc repository...")

################################################################################
# Download and patch repository
################################################################################

FetchContent_Declare(
   mimalloc_repo
   GIT_REPOSITORY https://github.com/microsoft/mimalloc.git
   GIT_SHALLOW 1
   GIT_TAG v2.1.9
   EXCLUDE_FROM_ALL
)
FetchContent_GetProperties(mimalloc_repo)
if(NOT mimalloc_repo_POPULATED)
   FetchContent_Populate(mimalloc_repo)
endif()

# Apply patch
lib_message("Applying patches...")
execute_process(
   COMMAND git apply ${CMAKE_CURRENT_LIST_DIR}/.patch
   WORKING_DIRECTORY ${mimalloc_repo_SOURCE_DIR}
)

# Copy overlay files
file(GLOB OVERLAY_FILES "${CMAKE_CURRENT_LIST_DIR}/*")
foreach(OVERLAY_FILE ${OVERLAY_FILES})
   message(STATUS "Copying ${OVERLAY_FILE}")
   file(COPY ${OVERLAY_FILE} DESTINATION ${mimalloc_repo_SOURCE_DIR})
endforeach()

################################################################################
# Create the target and expose any includes/defines
################################################################################

add_library(
   mimalloc OBJECT
   "${mimalloc_repo_SOURCE_DIR}/src/static.cc"
)
target_compile_definitions(mimalloc PRIVATE USERSPACE)
target_compile_definitions(mimalloc PRIVATE MI_MALLOC_OVERRIDE)
target_include_directories(
   mimalloc
   PRIVATE
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include/"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib"
   PUBLIC
   "${mimalloc_repo_SOURCE_DIR}/include"
)
target_link_options(
   mimalloc PRIVATE
   ${STANDARD_LINKER_FLAGS}
)
target_compile_options(
   mimalloc PRIVATE
   $<$<COMPILE_LANGUAGE:CXX>:${USER_CXX_FLAGS}>
   -Wno-c++11-narrowing -Wno-unused-function
   -mcpu=cortex-a72+fp
)
target_link_libraries(mimalloc cxx)
