################################################################################
# Colourized outputs and opt_message() function
# https://stackoverflow.com/questions/18968979/how-to-make-colorized-message-with-cmake
################################################################################

if(NOT WIN32)
   string(ASCII 27 Esc)
   set(ColourReset "${Esc}[m")
   set(ColourBold "${Esc}[1m")
   set(Red "${Esc}[31m")
   set(Green "${Esc}[32m")
   set(Yellow "${Esc}[33m")
   set(Blue "${Esc}[34m")
   set(Magenta "${Esc}[35m")
   set(Cyan "${Esc}[36m")
   set(White "${Esc}[37m")
   set(BoldRed "${Esc}[1;31m")
   set(BoldGreen "${Esc}[1;32m")
   set(BoldYellow "${Esc}[1;33m")
   set(BoldBlue "${Esc}[1;34m")
   set(BoldMagenta "${Esc}[1;35m")
   set(BoldCyan "${Esc}[1;36m")
   set(BoldWhite "${Esc}[1;37m")
endif()

function(opt_message)
   message(STATUS "${BoldMagenta}${ARGV}${ColourReset}")
endfunction()

################################################################################
# Add new userspace program function
################################################################################

# Define a global property to store all user program targets
define_property(GLOBAL
   PROPERTY USER_PROGRAM_TARGETS
   BRIEF_DOCS "List of all user program targets"
   FULL_DOCS "Global list of all targets created with add_user_program function"
)

# Helper function to get all user programs
function(get_all_user_programs output_var)
   get_property(targets
      GLOBAL
      PROPERTY USER_PROGRAM_TARGETS)
   set(${output_var} ${targets} PARENT_SCOPE)
endfunction()

function(add_user_program target_name)
   # Extract the source files from the remaining arguments
   cmake_parse_arguments(ARG "" "" "FILES" ${ARGN})
   # Create an executable target with the given name and source files
   add_executable(${target_name} ${ARG_FILES} ${USER_LIB_SOURCES})
   # Add the current source directory as an include path
   target_include_directories(
      ${target_name} PRIVATE
      "${CMAKE_CURRENT_LIST_DIR}/"
      "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include/"
      "${CMAKE_CURRENT_SOURCE_DIR}/lib"
   )
   # Set the user programs to output to /bin/
   set_target_properties(
      ${target_name}
      PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
   )
   # Add the USERSPACE define to the compilation
   target_compile_definitions(${target_name} PRIVATE USERSPACE)
   # Set compile and linker flags
   target_link_options(
      ${target_name} PRIVATE
      ${STANDARD_LINKER_FLAGS}
      LINKER:-T${CMAKE_CURRENT_SOURCE_DIR}/lib/user/linker.ld
   )
   target_compile_options(
      ${target_name} PRIVATE
      $<$<COMPILE_LANGUAGE:CXX>:${STANDARD_CXX_FLAGS}>
      -mgeneral-regs-only
   )
   # Link against the mimalloc library
   target_link_libraries(${target_name} mimalloc)
   # Add this target to our global list
   get_property(targets GLOBAL PROPERTY USER_PROGRAM_TARGETS)
   list(APPEND targets ${target_name})
   set_property(GLOBAL PROPERTY USER_PROGRAM_TARGETS ${targets})
endfunction()
