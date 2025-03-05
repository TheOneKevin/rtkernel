# Fake the assembler version, this has to be put before enable_language. We
# want to fake it because otherwise CMake takes forever to configure.
set(CMAKE_ASM_COMPILER_ID Clang)

# Do not let CMake add these stupid flags
set(CMAKE_C_FLAGS "")
set(CMAKE_CXX_FLAGS "")
set(CMAKE_C_LINK_FLAGS "")
set(CMAKE_CXX_LINK_FLAGS "")

# Enable C, C++ and Assembly
enable_language(C CXX ASM)

# Construct the linker flags
set(STANDARD_LINKER_FLAGS
   # Link in a freestanding environment
   -nostdlib -ffreestanding
   # Emit and keep debug symbols
   ${DEBUG_FLAGS}
   # Define the architecture
   --target=aarch64-none-elf
   # Force static linkage
   -fno-pie -static -Xlinker --apply-dynamic-relocs
   # Force clang to use ld.lld-*
   -fuse-ld=lld
   # Optimization options
   ${FLTO} ${OPTLEVEL} -Wl,--gc-sections -Wl,--as-needed
)

# Force the linker to use Clang frontend, because flags are easier to set
if(MY_LINKER_OVERRIDE STREQUAL "")
   set(CMAKE_LINKER ${CMAKE_CXX_COMPILER})
else()
   set(CMAKE_LINKER ${MY_LINKER_OVERRIDE})
endif()
info_message("Using linker ${CMAKE_LINKER}")
set(CMAKE_CXX_LINK_EXECUTABLE
   "<CMAKE_LINKER> <LINK_FLAGS> <LINK_LIBRARIES> <OBJECTS> -o <TARGET> <CMAKE_CXX_LINK_FLAGS>"
)
set(CONFIG_USE_PRIVATE_LIBGCC TRUE)

# Set the compiler target separately since it can avoid cmake to add the flag
# "-arch arm64" for macOS
set(CMAKE_CXX_COMPILER_TARGET "aarch64-none-elf")
set(CMAKE_C_COMPILER_TARGET "aarch64-none-elf")

# Construct compiler flags
set(STANDARD_CXX_FLAGS
   # Enable freestanding environment
   -ffreestanding -nostdinc++ -nostdlib++
   # Extra linking options
   -fno-pie -static
   # Emit and keep debug symbols
   ${DEBUG_FLAGS} ${OPTLEVEL} ${FLTO}
)

set(KERNEL_CXX_FLAGS
   ${STANDARD_CXX_FLAGS}
   # Disable RTTI and C++ Exceptions
   -fno-rtti -fno-exceptions
   # Compile with all the warnings
   -Wall -Wextra -Werror -Wno-vla-extension
   # Disable general architecture features
   -fno-omit-frame-pointer -fno-stack-protector -mno-red-zone
)

set(USER_CXX_FLAGS
   ${STANDARD_CXX_FLAGS}
   # Enable RTTI and force unwind table emission
   -funwind-tables
   -fexceptions
   -frtti
   # We should keep the frame pointer for stack traces
   -fno-omit-frame-pointer
   -mcpu=cortex-a72+fp

   -Wno-builtin-macro-redefined
   -U__STRICT_ANSI__
   -U__STDCPP_THREADS__
)

# Configure assembler command to use llvm-mc-*
string(JOIN " " STANDARD_ASM_FLAGS
   -n --assemble --filetype=obj --triple=aarch64-none-elf
)

# If debug symbols is enabled in assembler, we need llvm-symbolizer
set(CMAKE_ASM_COMPILE_OBJECT "<CMAKE_ASM_COMPILER> ${STANDARD_ASM_FLAGS} <SOURCE> -o <OBJECT>")
