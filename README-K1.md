Build instructions:
1. Clone this repository
2. `cd` into it
3. Run this monster command:
   ```
   rm -rf build && cmake -DCMAKE_C_COMPILER=/usr/bin/clang-15 -DCMAKE_CXX_COMPILER=/usr/bin/clang++-15 -DCMAKE_ASM_COMPILER=/usr/bin/llvm-mc-15 -DMY_OBJCOPY_EXEC_PATH=/usr/bin/llvm-objcopy-15 . -B build && make -j8 -C build
   ```
4. Then run it on hardware and it should just work
