# Download and set up Lua
lib_message("Downloading lua...")
add_tar_gz_dependency(
   URL "https://lua.org/ftp/lua-5.4.7.tar.gz"
   NAME "lua"
   VERSION "5.4.7"
   OUTPUT_DIR lua_source_dir
)
try_apply_patch(
   SOURCE_DIR "${lua_source_dir}/src"
   PATCH_FILE "${CMAKE_CURRENT_LIST_DIR}/.patch"
)
# Now lua_source_dir contains the path to the patched Lua source
message(STATUS "Lua source directory: ${lua_source_dir}")

set(lua_sources
   ${lua_source_dir}/src/lapi.c
   ${lua_source_dir}/src/lcode.c
   ${lua_source_dir}/src/lctype.c
   ${lua_source_dir}/src/ldebug.c
   ${lua_source_dir}/src/ldo.c
   ${lua_source_dir}/src/ldump.c
   ${lua_source_dir}/src/lfunc.c
   ${lua_source_dir}/src/lgc.c
   ${lua_source_dir}/src/llex.c
   ${lua_source_dir}/src/lmem.c
   ${lua_source_dir}/src/lobject.c
   ${lua_source_dir}/src/lopcodes.c
   ${lua_source_dir}/src/lparser.c
   ${lua_source_dir}/src/lstate.c
   ${lua_source_dir}/src/lstring.c
   ${lua_source_dir}/src/ltable.c
   ${lua_source_dir}/src/ltm.c
   ${lua_source_dir}/src/lundump.c
   ${lua_source_dir}/src/lvm.c
   ${lua_source_dir}/src/lzio.c

   ${lua_source_dir}/src/lauxlib.c
   ${lua_source_dir}/src/lbaselib.c
   # ${lua_source_dir}/src/lcorolib.c # Coroutines
   # ${lua_source_dir}/src/ldblib.c # Debug
   # ${lua_source_dir}/src/liolib.c # I/O + Files
   # ${lua_source_dir}/src/lmathlib.c # Requires compiler-rt for us :/
   # ${lua_source_dir}/src/loadlib.c # Dynamic loading (dyld)
   # ${lua_source_dir}/src/loslib.c # UNIX OS support
   ${lua_source_dir}/src/lstrlib.c
   ${lua_source_dir}/src/ltablib.c
   # ${lua_source_dir}/src/lutf8lib.c # Requires locale support
   ${lua_source_dir}/src/linit.c

   ${lua_source_dir}/src/luac.c
)

add_library(
   lua STATIC ${lua_sources}
)
set_source_files_properties(${lua_sources} PROPERTIES LANGUAGE CXX)
target_compile_definitions(
   lua PRIVATE USERSPACE MAKE_LUAC l_signalT=int
)
target_include_directories(
   lua
   PRIVATE
   "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include/"
   "${CMAKE_CURRENT_SOURCE_DIR}/lib"
   PUBLIC
   "${lua_source_dir}/src/"
)
target_link_options(
   lua PRIVATE
   ${STANDARD_LINKER_FLAGS}
)
target_compile_options(
   lua PRIVATE
   ${USER_CXX_FLAGS} ${USERLIB_EXTRA_COMPILE_FLAGS}
   -Wno-c++11-narrowing -Wno-unused-function
)
target_link_libraries(lua cxx mimalloc)
