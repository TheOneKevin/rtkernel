################################################################################
# Download and patch repository
################################################################################

FetchContent_Declare(
   newlib_overlay_repo
   GIT_REPOSITORY  https://sourceware.org/git/newlib-cygwin.git
   GIT_TAG 5e5e51f1dc56a99eb4648c28e00d73b6ea44a8b0
   # GIT_SHALLOW 1
   EXCLUDE_FROM_ALL
)
FetchContent_GetProperties(newlib_overlay_repo)
if(NOT newlib_overlay_repo_POPULATED)
   lib_message("Cloning newlib overlay (this will be slow)...")
   FetchContent_Populate(newlib_overlay_repo)
   try_apply_patch(
      SOURCE_DIR "${newlib_overlay_repo_SOURCE_DIR}"
      PATCH_FILE "${CMAKE_CURRENT_LIST_DIR}/newlib.patch"
   )
endif()

FetchContent_Declare(
   libc_repo
   GIT_REPOSITORY https://github.com/embeddedartistry/libc.git
   GIT_TAG ca1324c2488cc2ca310243bdce705cb107766a56
   GIT_SUBMODULES openlibm printf
   GIT_SUBMODULES_RECURSE OFF
   EXCLUDE_FROM_ALL
)
FetchContent_GetProperties(libc_repo)
if(NOT libc_repo_POPULATED)
   lib_message("Cloning the libc repository...")
   FetchContent_Populate(libc_repo)
   try_apply_patch(
      SOURCE_DIR "${libc_repo_SOURCE_DIR}"
      PATCH_FILE "${CMAKE_CURRENT_LIST_DIR}/libc.patch"
   )
   file(GLOB OVERLAY_FILES
      "${CMAKE_CURRENT_LIST_DIR}/include/*"
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/_ansi.h"
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/_newlib_version.h"
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/newlib.h"
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/time.h"
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/unistd.h"
   )
   foreach(OVERLAY_FILE ${OVERLAY_FILES})
      message(VERBOSE "Copying ${OVERLAY_FILE}")
      file(COPY ${OVERLAY_FILE} DESTINATION ${libc_repo_SOURCE_DIR}/include)
   endforeach()
   file(
      COPY
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/sys"
      DESTINATION
      "${libc_repo_SOURCE_DIR}/include/"
   )
   file(
      COPY
      "${newlib_overlay_repo_SOURCE_DIR}/newlib/libc/include/machine"
      DESTINATION
      "${libc_repo_SOURCE_DIR}/include/"
   )
endif()

################################################################################
# Define the target + Manually add the sources
################################################################################

file(
   GLOB LIBC_GLOB_SOURCES
   "${libc_repo_SOURCE_DIR}/src/ctype/*.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/*.c"
   "${libc_repo_SOURCE_DIR}/src/stdio/*.c"
   "${libc_repo_SOURCE_DIR}/src/string/*.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/*.c"
   "${libc_repo_SOURCE_DIR}/openlibm/src/e_pow*.c"
   "${libc_repo_SOURCE_DIR}/openlibm/src/e_sqrt*.c"
   "${libc_repo_SOURCE_DIR}/openlibm/src/e_fmod*.c"
   "${libc_repo_SOURCE_DIR}/openlibm/src/e_exp*.c"
   "${libc_repo_SOURCE_DIR}/openlibm/src/s_*.c"
)
list(REMOVE_ITEM LIBC_GLOB_SOURCES "${libc_repo_SOURCE_DIR}/openlibm/src/s_atanl.c")
list(REMOVE_ITEM LIBC_GLOB_SOURCES "${libc_repo_SOURCE_DIR}/src/stdio/putchar_native.c")
list(REMOVE_ITEM LIBC_GLOB_SOURCES "${libc_repo_SOURCE_DIR}/src/stdio/putchar.c")

add_library(c STATIC

   "${libc_repo_SOURCE_DIR}/printf/src/printf/printf.c"

   "${libc_repo_SOURCE_DIR}/arch/aarch64/src/__aeabi_atexit.c"

   "${libc_repo_SOURCE_DIR}/src/crt/_Exit.c"
   "${libc_repo_SOURCE_DIR}/src/crt/abort.c"
   "${libc_repo_SOURCE_DIR}/src/crt/at_exit.c"
   "${libc_repo_SOURCE_DIR}/src/crt/at_quick_exit.c"
   "${libc_repo_SOURCE_DIR}/src/crt/crt.c"
   "${libc_repo_SOURCE_DIR}/src/crt/cxa_atexit.c"
   "${libc_repo_SOURCE_DIR}/src/crt/exit.c"
   "${libc_repo_SOURCE_DIR}/src/crt/quick_exit.c"

   "${libc_repo_SOURCE_DIR}/src/assert/assert.c"
   "${libc_repo_SOURCE_DIR}/src/locale/langinfo.c"

   "${libc_repo_SOURCE_DIR}/src/support/fls.c"
   "${libc_repo_SOURCE_DIR}/src/support/flsl.c"
   "${libc_repo_SOURCE_DIR}/src/support/flsll.c"

   "${libc_repo_SOURCE_DIR}/openlibm/aarch64/fenv.c"

   # Our custom implementations
   "${CMAKE_CURRENT_LIST_DIR}/src/fprintf.c"
   "${CMAKE_CURRENT_LIST_DIR}/src/strtod.c"

   ${LIBC_GLOB_SOURCES}
)

################################################################################
# Expose any compile definitions + system headers
################################################################################

target_compile_definitions(
   c
   PRIVATE USERSPACE
   PRIVATE __BSD_VISIBLE=1
   PUBLIC PRINTF_ALIAS_STANDARD_FUNCTION_NAMES_HARD=1
   PUBLIC _SYS__STDINT_H
)

target_include_directories(c SYSTEM PUBLIC
   "${libc_repo_SOURCE_DIR}/include"
   "${libc_repo_SOURCE_DIR}/arch/aarch64/include"
   "${libc_repo_SOURCE_DIR}/openlibm/include"
   "${libc_repo_SOURCE_DIR}/openlibm/src"
   "${libc_repo_SOURCE_DIR}/printf/src/"
)
target_link_options(c PRIVATE ${STANDARD_LINKER_FLAGS})
target_compile_options(c PRIVATE ${USER_CXX_FLAGS} ${USERLIB_EXTRA_COMPILE_FLAGS} -Wno-everything)
