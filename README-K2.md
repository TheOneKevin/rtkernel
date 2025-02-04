All build commands are to be run from the root of the project folder.

Our build command has now evolved into this:
```bash
rm -rf build && cmake -DCMAKE_C_COMPILER=/usr/bin/clang-15 -DCMAKE_CXX_COMPILER=/usr/bin/clang++-15 -DCMAKE_ASM_COMPILER=/usr/bin/llvm-mc-17 -DMY_OBJCOPY_EXEC_PATH=/usr/bin/llvm-objcopy-17 -DLOG_ENABLE=OFF -DVARIANT=k2-perf -DCACHEMODE=bcache -DOPT_ENABLE=OFF . -B build && make -j8 -C build
```
Take note of the options:
```
-DVARIANT=k2-rps,k2-perf
-DCACHEMODE=nocache,icache,dcache,bcache
-DOPT_ENABLE=ON,OFF
```
Which describes (in order):
- Build subproject is: RPS or Performance measurement
- PE cache mode is: no cache, I$ only, D$ only, both caches
- Optimization is: on, off

Further note that the command to build the RPS server demo should be:
```bash
rm -rf build && cmake -DCMAKE_C_COMPILER=/usr/bin/clang-15 -DCMAKE_CXX_COMPILER=/usr/bin/clang++-15 -DCMAKE_ASM_COMPILER=/usr/bin/llvm-mc-17 -DMY_OBJCOPY_EXEC_PATH=/usr/bin/llvm-objcopy-17 -DLOG_ENABLE=OFF -DVARIANT=k2-rps -DCACHEMODE=bcache -DOPT_ENABLE=OFF . -B build && make -j8 -C build
```
And the command to build the performance measurement project was listed above that.
