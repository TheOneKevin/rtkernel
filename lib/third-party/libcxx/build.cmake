################################################################################
# Download and patch repository
################################################################################

FetchContent_Declare(
   libcpp_repo
   GIT_REPOSITORY https://github.com/embeddedartistry/libcpp.git
   GIT_TAG 578dbdf9fbdad2e412759763606c181a9b159506
   # Manually pull submodules after updating the .gitmodules file later
   GIT_SUBMODULES ""
   GIT_SUBMODULES_RECURSE OFF
   EXCLUDE_FROM_ALL
)
FetchContent_GetProperties(libcpp_repo)
if(NOT libcpp_repo_POPULATED)
   lib_message("Cloning the libcxx repositories (this will be slow)...")
   FetchContent_Populate(libcpp_repo)

   lib_message("Update .gitmodules to use HTTPS")
   execute_process(
      COMMAND sed -i -e "s|git@github.com:|https://github.com/|g" .gitmodules
      WORKING_DIRECTORY ${libcpp_repo_SOURCE_DIR}
      RESULT_VARIABLE check_result
      ERROR_VARIABLE check_error
      OUTPUT_QUIET
   )
   if(NOT check_result EQUAL 0)
      message(FATAL_ERROR "Update .gitmodules failed: ${check_error}")
   endif()

   lib_message("Pulling submodules for libcxx now...")
   execute_process(
      COMMAND git submodule sync -- libcxx libcxxabi
      WORKING_DIRECTORY ${libcpp_repo_SOURCE_DIR}
      RESULT_VARIABLE check_result
      ERROR_VARIABLE check_error
      OUTPUT_QUIET
   )
   if(NOT check_result EQUAL 0)
      message(FATAL_ERROR "Git submodule sync failed: ${check_error}")
   endif()
   execute_process(
      COMMAND git submodule update --init libcxx libcxxabi
      WORKING_DIRECTORY ${libcpp_repo_SOURCE_DIR}
      RESULT_VARIABLE check_result
      ERROR_VARIABLE check_error
      OUTPUT_QUIET
   )
   if(NOT check_result EQUAL 0)
      message(FATAL_ERROR "Git submodule update --init failed: ${check_error}")
   endif()

   try_apply_patch(
      SOURCE_DIR "${libcpp_repo_SOURCE_DIR}/"
      PATCH_FILE "${CMAKE_CURRENT_LIST_DIR}/libcpp-repo.patch"
   )
   try_apply_patch(
      SOURCE_DIR "${libcpp_repo_SOURCE_DIR}/libcxx"
      PATCH_FILE "${CMAKE_CURRENT_LIST_DIR}/libcxx.patch"
   )
endif()

################################################################################
# Manually add the sources
################################################################################

set(libcxxabi_files
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_aux_runtime.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_default_handlers.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++abi/cxa_handlers.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_unexpected.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_vector.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_virtual.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/fallback_malloc.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/private_typeinfo.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/stdlib_exception.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/stdlib_typeinfo.cpp

   ${libcpp_repo_SOURCE_DIR}/src/c++abi/abort_message.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++abi/cxa_guard.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++abi/stdlib_stdexcept.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++abi/cxa_demangle.cpp
)

set(libcxx_files
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/algorithm.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/any.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/bind.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/charconv.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/condition_variable.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/condition_variable_destructor.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/exception.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/functional.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/future.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/hash.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/ios.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/memory.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/mutex.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/mutex_destructor.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++/new_terminate_badalloc.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/optional.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/regex.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/shared_mutex.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/strstream.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/system_error.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/typeinfo.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/utility.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/valarray.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/variant.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/vector.cpp

   ${libcpp_repo_SOURCE_DIR}/src/c++/debug.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++/locale.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++/string.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++/random.cpp
   ${libcpp_repo_SOURCE_DIR}/src/c++/stdexcept.cpp

   ${libcpp_repo_SOURCE_DIR}/libcxx/src/iostream.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxx/src/filesystem/directory_iterator.cpp
	${libcpp_repo_SOURCE_DIR}/libcxx/src/filesystem/operations.cpp
   # ${libcpp_repo_SOURCE_DIR}/libcxx/src/filesystem/int128_builtins.cpp

   ${libcpp_repo_SOURCE_DIR}/libcxx/src/experimental/memory_resource.cpp
)

################################################################################
# Define library's exported includes and such
################################################################################

set(libcxx_system_includes
   ${CMAKE_CURRENT_LIST_DIR}/include
   ${libcpp_repo_SOURCE_DIR}/include/c++/
   ${libcpp_repo_SOURCE_DIR}/include/c++abi/
   ${libcpp_repo_SOURCE_DIR}/libcxx/include
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/include
   ${libcpp_repo_SOURCE_DIR}/extensions
)

set(libcxx_private_includes )

################################################################################
# Define compile flags
################################################################################

set(libcxxabi_compile_flags
   ${USER_CXX_FLAGS} ${USERLIB_EXTRA_COMPILE_FLAGS}
   -Wno-everything
   -fno-lto
)

set(libcxx_compile_flags
   ${USER_CXX_FLAGS} ${USERLIB_EXTRA_COMPILE_FLAGS}
   -Wno-everything
   -fvisibility-inlines-hidden
   -fvisibility=hidden
)

opt_message("Enabled userspace exceptions")
list(
   APPEND libcxxabi_files
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_exception.cpp
   ${libcpp_repo_SOURCE_DIR}/libcxxabi/src/cxa_exception_storage.cpp
   # We always use our CXA Personality because the standard one doesn't support GCC
   ${libcpp_repo_SOURCE_DIR}/src/c++abi/cxa_personality.cpp
)

################################################################################
# Define targets and expose any compile definitions
################################################################################

add_library(cxxabi STATIC ${libcxxabi_files})
add_library(cxx STATIC ${libcxx_files})
target_include_directories(cxxabi SYSTEM PUBLIC ${libcxx_system_includes})
target_include_directories(cxx SYSTEM PUBLIC ${libcxx_system_includes})
target_include_directories(cxxabi PRIVATE ${libcxx_private_includes})
target_include_directories(cxx PRIVATE ${libcxx_private_includes})
target_compile_definitions(
   cxxabi
   PRIVATE _POSIX_MEMALIGN_VISIBLE
   PRIVATE LIBCXXABI_USE_LLVM_UNWINDER
   PRIVATE LIBCXXABI_USE_LLVM_UNWINDER
   PRIVATE _LIBCXXABI_HAS_NO_THREADS
   PRIVATE LIBCXXABI_BAREMETAL
   PRIVATE HAVE___CXA_THREAD_ATEXIT_IMPL
   # Let C++ library know we are building libcxxabi
   PRIVATE _LIBCXXABI_BUILDING_LIBRARY
   # Bring back `std::unexpected`, which is removed in C++17, to support pre-C++17.
   PRIVATE _LIBCPP_ENABLE_CXX17_REMOVED_UNEXPECTED_FUNCTIONS
   # ABI needs GNU functions to compile/link
   PRIVATE _GNU_SOURCE
)
target_compile_definitions(
   cxx
   PUBLIC _POSIX_MEMALIGN_VISIBLE
   PUBLIC _LIBCPP_DISABLE_NEW_DELETE_DEFINITIONS
   PUBLIC _LIBCPP_BUILD_STATIC
   PUBLIC _LIBCPP_BUILDING_LIBRARY
   PUBLIC _LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER
   PUBLIC LIBCXX_BUILDING_LIBCXXABI
   # Define we don't touch libcpp debug settings,
   PUBLIC _LIBCPP_DEBUG=0
   # STL needs GNU functions to compile/link
   PUBLIC _GNU_SOURCE
)

target_link_options(
   cxxabi PRIVATE
   ${STANDARD_LINKER_FLAGS}
)

target_link_options(
   cxx PRIVATE
   ${STANDARD_LINKER_FLAGS}
)

target_compile_options(cxxabi PRIVATE ${libcxxabi_compile_flags})
target_compile_options(cxx PRIVATE ${libcxx_compile_flags})
target_link_libraries(cxxabi c)
target_link_libraries(cxx c)
