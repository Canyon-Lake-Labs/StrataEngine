# Building on Linux
Requires CMake 3.20+, a C++20 compiler, GLFW, OpenAL, Lua 5.4, and X11/GL development headers.
```
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug \
  -DSTRATA_DEPS_DIR=<prefix> -DCMAKE_LIBRARY_PATH=<libs> -DCMAKE_INCLUDE_PATH=<includes>
cmake --build build-make -j4
```
The `-D` dependency flags are only needed for dependencies installed in a non-standard prefix. New `.cpp` files require re-running the configure step (sources are globbed). Resources/ and Templates/ are copied beside the binaries after each build.
Native file dialogs use `zenity` or `kdialog` when installed.

## Portable package

After a successful Linux build:

```sh
./Scripts/package-linux.sh
```

This creates `dist/linux/StrataEngine-0.3.11-linux-x86_64.tar.gz` containing the
native `StrataEditor`, `StrataPlayer`, templates, resources, docs, and launcher.
It is a portable tarball, not an AppImage. The app uses the system OpenGL, X11
and OpenAL runtime libraries; it does not bundle those system libraries.
