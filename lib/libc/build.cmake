lib_message("Cloning the libc repository...")

# Clone the repository and make the directory available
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
   FetchContent_Populate(libc_repo)
endif()

# Apply patch
lib_message("Applying patches...")
execute_process(
   COMMAND git apply ${CMAKE_CURRENT_LIST_DIR}/.patch
   WORKING_DIRECTORY ${libc_repo_SOURCE_DIR}
)

################################################################################
# Define the target + Manually add the sources
################################################################################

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

   "${libc_repo_SOURCE_DIR}/src/ctype/isalnum.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isalpha.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isascii.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isblank.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/iscntrl.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isdigit.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isgraph.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/islower.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isprint.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/ispunct.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isspace.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isupper.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/isxdigit.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/toascii.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/tolower.c"
   "${libc_repo_SOURCE_DIR}/src/ctype/toupper.c"

   "${libc_repo_SOURCE_DIR}/src/locale/langinfo.c"

   "${libc_repo_SOURCE_DIR}/src/stdlib/abs.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/atof.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/atoi.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/atol.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/atoll.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/bsearch.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/calloc.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/div.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/heapsort_r.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/heapsort.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/imaxabs.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/imaxdiv.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/labs.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/ldiv.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/llabs.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/lldiv.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/qsort_r.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/qsort.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/rand.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/realloc.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/strtol.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/strtold.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/strtoul.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/strtoll.c"
   "${libc_repo_SOURCE_DIR}/src/stdlib/strtoull.c"

   "${libc_repo_SOURCE_DIR}/src/stdio/fprintf.c"

   "${libc_repo_SOURCE_DIR}/src/string/memcmp.c"
   "${libc_repo_SOURCE_DIR}/src/string/memcpy.c"
   "${libc_repo_SOURCE_DIR}/src/string/memmem.c"
   "${libc_repo_SOURCE_DIR}/src/string/memmove.c"
   "${libc_repo_SOURCE_DIR}/src/string/memchr.c"
   "${libc_repo_SOURCE_DIR}/src/string/memrchr.c"
   "${libc_repo_SOURCE_DIR}/src/string/memset.c"
   "${libc_repo_SOURCE_DIR}/src/string/strcat.c"
   "${libc_repo_SOURCE_DIR}/src/string/strchr.c"
   "${libc_repo_SOURCE_DIR}/src/string/strchrnul.c"
   "${libc_repo_SOURCE_DIR}/src/string/strcmp.c"
   "${libc_repo_SOURCE_DIR}/src/string/strcoll.c"
   "${libc_repo_SOURCE_DIR}/src/string/strcpy.c"
   "${libc_repo_SOURCE_DIR}/src/string/strcspn.c"
   "${libc_repo_SOURCE_DIR}/src/string/strdup.c"
   "${libc_repo_SOURCE_DIR}/src/string/strerror.c"
   "${libc_repo_SOURCE_DIR}/src/string/strerror_r.c"
   "${libc_repo_SOURCE_DIR}/src/string/strlen.c"
   "${libc_repo_SOURCE_DIR}/src/string/strncat.c"
   "${libc_repo_SOURCE_DIR}/src/string/strncmp.c"
   "${libc_repo_SOURCE_DIR}/src/string/strncpy.c"
   "${libc_repo_SOURCE_DIR}/src/string/strndup.c"
   "${libc_repo_SOURCE_DIR}/src/string/strnlen.c"
   "${libc_repo_SOURCE_DIR}/src/string/strnstr.c"
   "${libc_repo_SOURCE_DIR}/src/string/strpbrk.c"
   "${libc_repo_SOURCE_DIR}/src/string/strrchr.c"
   "${libc_repo_SOURCE_DIR}/src/string/strspn.c"
   "${libc_repo_SOURCE_DIR}/src/string/strstr.c"
   "${libc_repo_SOURCE_DIR}/src/string/strtok.c"
   "${libc_repo_SOURCE_DIR}/src/string/strxfrm.c"

   "${libc_repo_SOURCE_DIR}/src/support/fls.c"
   "${libc_repo_SOURCE_DIR}/src/support/flsl.c"
   "${libc_repo_SOURCE_DIR}/src/support/flsll.c"

   "${libc_repo_SOURCE_DIR}/src/wchar/iswalnum.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswalpha.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswblank.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswcntrl.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswalnum.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswalpha.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswblank.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswcntrl.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswctype.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswdigit.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswgraph.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswlower.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswprint.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswpunct.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswspace.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswupper.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/iswxdigit.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/towccase.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/towctrans.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/towlower.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/towupper.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/wcswidth.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/wctrans.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/wctype.c"
   "${libc_repo_SOURCE_DIR}/src/wchar/wcwidth.c"
)

################################################################################
# Expose any compile definitions + system headers
################################################################################

target_compile_definitions(
   c
   PRIVATE USERSPACE
   PUBLIC PRINTF_ALIAS_STANDARD_FUNCTION_NAMES_HARD=1
)

target_include_directories(c SYSTEM PUBLIC
   "${libc_repo_SOURCE_DIR}/include"
   "${libc_repo_SOURCE_DIR}/arch/aarch64/include"
   "${libc_repo_SOURCE_DIR}/openlibm/include"
   "${libc_repo_SOURCE_DIR}/openlibm/src"
   "${libc_repo_SOURCE_DIR}/printf/src/"
)
target_link_options(c PRIVATE ${STANDARD_LINKER_FLAGS})
target_compile_options(c PRIVATE ${STANDARD_CXX_FLAGS})
