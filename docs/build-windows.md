# Building on Windows
The CMake file has Windows branches (MSVC flags, link libraries). A **MinGW-w64 GCC 14 cross-compile has succeeded** on Linux; the resulting PE32+ binaries are in `dist/windows/`. **The Windows runtime has not been executed** and MSVC has not been tested here.
```
cmake -S . -B build -G "Visual Studio 17 2022" -DSTRATA_DEPS_DIR=<prefix>
cmake --build build --config Release
```
There is no native file dialog on Windows yet: type paths into the project manager fields.

## Presets and CI
`CMakePresets.json` defines `windows-msvc` (Visual Studio 2022) and `windows-mingw` (Ninja + MinGW-w64). `.github/workflows/build.yml` has a Windows MSVC compile job and an experimental MinGW cross-compile job. The MinGW cross-build was run locally with GCC 14 and produced `StrataEditor.exe`/`StrataPlayer.exe`; **MSVC, the Windows runtime (window, GL, audio, `run.bat`), and the CI workflow remain unverified.** CI at best proves compilation and unit tests, never the interactive runtime. Known Windows caveats: no native file dialog (Build > Export Standalone falls back to `<project>/Build/<name>`), and some unit tests use `/tmp` paths and will fail on Windows until made portable.

## Portable Windows folder

After a MinGW cross-build, run:

```sh
./Scripts/package-windows.sh
```

It creates `dist/windows/StrataEngine-0.1.0/` with the editor, player, required
MinGW runtime DLLs, templates, resources, and licenses. This is a compile-level
artifact; it has not been executed on Windows.
