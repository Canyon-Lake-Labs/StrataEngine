# Building on Windows
The CMake file has Windows branches (MSVC flags, link libraries), but **a Windows build has not been verified in Phase 1**.
```
cmake -S . -B build -G "Visual Studio 17 2022" -DSTRATA_DEPS_DIR=<prefix>
cmake --build build --config Release
```
There is no native file dialog on Windows yet: type paths into the project manager fields.
