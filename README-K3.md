Build instructions:
1. Clone this repository

2. `cd` into it

3. Grab a version of LLD that I built
   ```shell
   export PATH=$PATH:/u1/k22dai/cs452/llvm-project-llvmorg-17.0.6/build/bin/
   ```
   as the school doesn't have version 17 of LLD. If you cannot obtain this image, see note in the next step.

4. Run CMake to configure the project with full optimization:
   ```shell
   cmake . -B build -DENABLE_O3=ON -DENABLE_DEBUG=OFF -DDEFAULT_BOOTARGS="init=bin/k3init.elf logmask=7"
   ```

   **If the previous step does not work for you, you may configure with this**
   ```shell
   cmake . -B build -DMY_LINKER_OVERRIDE=/usr/bin/clang++-15 -DENABLE_LTO=OFF -DENABLE_O3=ON -DENABLE_DEBUG=OFF -DDEFAULT_BOOTARGS="init=bin/k3init.elf logmask=7"
   ```

5. Run Make
   ```shell
   make -C build -j16
   ```

6. Inside the `./build` directory, you should see `kernel8.img`.

7. Then run it on hardware and it should just work.
