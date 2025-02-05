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
# Compilation option definition and parsing
################################################################################

option(ENABLE_LOGS "Enable logging messages in the kernel" OFF)
option(ENABLE_ASSERTS "Enable kernel asserts" OFF)
option(ENABLE_O3 "Enable -O3 optimization. Overrides OPTLEVEL" OFF)
option(ENABLE_LTO "Enable inter-module optimization" ON)
if(NOT DEFINED OPTLEVEL)
   set(OPTLEVEL "-O0")
endif()

if(ENABLE_LTO)
   set(FLTO "-flto")
   opt_message("Compiling with LTO (Link-Time Optimization) ENABLED")
else()
   set(FLTO "")
   opt_message("Compiling with LTO (Link-Time Optimization) DISABLED")
endif()
if(ENABLE_O3)
   set(OPTLEVEL "-O3")
endif()
opt_message("Optimization level: ${OPTLEVEL}")
if(ENABLE_LOGS)
   opt_message("Compiling with kernel logging ENABLED")
   add_compile_definitions(ENABLE_LOGS)
else()
   opt_message("Compiling with kernel logging DISABLED")
endif()
if(ENABLE_ASSERTS)
   opt_message("Compiling with kernel assertions ENABLED")
   add_compile_definitions(ENABLE_ASSERTS)
else()
   opt_message("Compiling with kernel assertions ENABLED")
endif()
