# FIXME(kevin): Detect latest Clang + Objcopy versions too
if(NOT DEFINED MY_OBJCOPY_EXEC_PATH)
   message(FATAL_ERROR "Please set MY_OBJCOPY_EXEC_PATH to the path of llvm-objcopy.")
endif()

# Check that we are using LLVM/Clang instead of GCC
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
   message(FATAL_ERROR "CMake is not configured to use Clang.")
elseif(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 15)
   message(STATUS "Success! Found clang version ${CMAKE_CXX_COMPILER_VERSION}")
else()
   message(FATAL_ERROR "Cannot find Clang >= 14. Found ${CMAKE_CXX_COMPILER_VERSION}")
endif()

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
   -g -gdwarf-4
   # Define the architecture
   --target=aarch64-none-elf
   # Force static linkage
   -fno-pie -static -Xlinker --apply-dynamic-relocs
   # Force clang to use ld.lld-*
   -fuse-ld=lld
)

# Force the linker to use Clang frontend, because flags are easier to set
set(CMAKE_LINKER ${CMAKE_CXX_COMPILER})
set(CMAKE_CXX_LINK_EXECUTABLE
   "<CMAKE_LINKER> <LINK_FLAGS> <OBJECTS> -o <TARGET> <CMAKE_CXX_LINK_FLAGS>"
)
set(CONFIG_USE_PRIVATE_LIBGCC TRUE)

# Set the compiler target separately since it can avoid cmake to add the flag
# "-arch arm64" for macOS
set(CMAKE_CXX_COMPILER_TARGET "aarch64-none-elf")

if(ENABLE_OPT)
   message(STATUS "Building with optimzations enabled")
   set(OPT "-O3")
else()
   message(STATUS "Building with optimzations disabled")
   set(OPT "-Og")
endif()

# Construct compiler flags
set(STANDARD_CXX_FLAGS
   # Compile with all the warnings
   -Wall -Wextra -Werror
   # Allow warnings
   -Wno-vla-extension
   # Enable freestanding environment
   -ffreestanding -nostdinc++ -nostdlib++
   # Disable RTTI and C++ Exceptions
   -fno-rtti -fno-exceptions
   # Disable general architecture features
   -fno-omit-frame-pointer -fno-stack-protector -mno-red-zone -mgeneral-regs-only
   # Extra linking options
   -fno-pie -static
   # Emit and keep debug symbols
   -g -gdwarf-4 ${OPT}
)

# Configure assembler command to use llvm-mc-*
string(JOIN " " STANDARD_ASM_FLAGS
   -n --assemble --filetype=obj --triple=aarch64-none-elf
)

# If debug symbols is enabled in assembler, we need llvm-symbolizer
set(CMAKE_ASM_COMPILE_OBJECT "<CMAKE_ASM_COMPILER> ${STANDARD_ASM_FLAGS} <SOURCE> -o <OBJECT>")
