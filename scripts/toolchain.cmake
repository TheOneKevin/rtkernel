# Check that we are using LLVM/Clang instead of GCC
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
   message(FATAL_ERROR "CMake is not configured to use Clang.")
elseif(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER 14)
   message(CHECK_FAIL "Cannot find Clang >= 14. Found ${CMAKE_CXX_COMPILER_VERSION}")
else()
   message(CHECK_FAIL "Success! Found version ${CMAKE_CXX_COMPILER_VERSION}")
endif()

set(STANDARD_LINKER_FLAGS
   -lgcc -nostdlib -ffreestanding -g -gdwarf-4
)
set(STANDARD_CXX_FLAGS
   # Compile with all the warnings
   -Wall -Wextra -Werror

   -fno-rtti -fno-exceptions -nostdinc++
   -fno-omit-frame-pointer -fno-stack-protector
   -ffreestanding -mno-red-zone
)
set(DEBUG_CXX_FLAGS
   -g -gdwarf-4 -Og
)
