# Building on Linux
Requires CMake 3.20+, a C++20 compiler, GLFW, OpenAL, Lua 5.4, and X11/GL development headers.
```
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug \
  -DSTRATA_DEPS_DIR=<prefix> -DCMAKE_LIBRARY_PATH=<libs> -DCMAKE_INCLUDE_PATH=<includes>
cmake --build build-make -j4
```
The `-D` dependency flags are only needed for dependencies installed in a non-standard prefix. New `.cpp` files require re-running the configure step (sources are globbed). Resources/ and Templates/ are copied beside the binaries after each build.
Native file dialogs use `zenity` or `kdialog` when installed.
