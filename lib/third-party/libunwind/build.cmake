################################################################################
# Download and patch repository
################################################################################

FetchContent_Declare(
   libunwind_repo
   GIT_REPOSITORY https://github.com/llvm-mirror/libunwind.git
   GIT_TAG 3e6ec2ae9afaa3683269b690612f84d907943ea2
   EXCLUDE_FROM_ALL
)
FetchContent_GetProperties(libunwind_repo)
if(NOT libunwind_repo_POPULATED)
   lib_message("Cloning the libunwind repository...")
   FetchContent_Populate(libunwind_repo)
   try_apply_patch(
      SOURCE_DIR "${libunwind_repo_SOURCE_DIR}"
      PATCH_FILE "${CMAKE_CURRENT_LIST_DIR}/.patch"
   )
endif()

################################################################################
# Manually add the sources
################################################################################

set(LIBUNWIND_CXX_SOURCES
   ${libunwind_repo_SOURCE_DIR}/src/libunwind.cpp
   ${libunwind_repo_SOURCE_DIR}/src/Unwind-EHABI.cpp
   ${libunwind_repo_SOURCE_DIR}/src/Unwind-seh.cpp
)
set(LIBUNWIND_C_SOURCES
   ${libunwind_repo_SOURCE_DIR}/src/UnwindLevel1.c
   ${libunwind_repo_SOURCE_DIR}/src/UnwindLevel1-gcc-ext.c
   ${libunwind_repo_SOURCE_DIR}/src/Unwind-sjlj.c
)
set_source_files_properties(
   ${LIBUNWIND_C_SOURCES}
   PROPERTIES
   COMPILE_FLAGS "-std=c99"
)
set(LIBUNWIND_ASM_SOURCES
   ${libunwind_repo_SOURCE_DIR}/src/UnwindRegistersRestore.S
   ${libunwind_repo_SOURCE_DIR}/src/UnwindRegistersSave.S
)
set_source_files_properties(
   ${LIBUNWIND_ASM_SOURCES}
   PROPERTIES
   LANGUAGE C
   COMPILE_FLAGS "-x assembler-with-cpp"
)

################################################################################
# Create custom target
################################################################################

add_library(
   unwind STATIC
   ${LIBUNWIND_CXX_SOURCES}
   ${LIBUNWIND_C_SOURCES}
   ${LIBUNWIND_ASM_SOURCES}
)

target_include_directories(
   unwind PRIVATE
   ${libunwind_repo_SOURCE_DIR}/include/
   ${libunwind_repo_SOURCE_DIR}/src/
)

target_link_options(unwind PRIVATE ${STANDARD_LINKER_FLAGS})

target_compile_options(
   unwind PRIVATE
   ${USER_CXX_FLAGS} ${USERLIB_EXTRA_COMPILE_FLAGS}
   -fno-lto
   # Private options only when building this library
   -UNDEBUG
   -D_LIBUNWIND_HAS_NO_THREADS
   -D_LIBUNWIND_IS_BAREMETAL
   -D__aarch64__
)

target_link_libraries(unwind cxxabi cxx)
