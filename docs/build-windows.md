# Building on Windows
The CMake file has Windows branches (MSVC flags, link libraries), but **a Windows build has not been verified in Phase 1**.
```
cmake -S . -B build -G "Visual Studio 17 2022" -DSTRATA_DEPS_DIR=<prefix>
cmake --build build --config Release
```
There is no native file dialog on Windows yet: type paths into the project manager fields.

## Presets and CI
`CMakePresets.json` defines `windows-msvc` (Visual Studio 2022) and `windows-mingw` (Ninja + MinGW-w64). `.github/workflows/build.yml` has a Windows MSVC compile job and an experimental MinGW cross-compile job. **None of these have been run by us; a Windows build and the Windows runtime (window, GL, audio, export launcher `run.bat`) are unverified.** CI at best proves compilation and unit tests, never the interactive runtime. Known Windows caveats: no native file dialog (Build > Export Standalone falls back to `<project>/Build/<name>`), and some unit tests use `/tmp` paths and will fail on Windows until made portable.
