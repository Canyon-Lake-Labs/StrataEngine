# Building on Windows
The CMake file has Windows branches for MSVC and MinGW. A MinGW-w64 GCC 14 cross-compile succeeded on Linux; the PE32+ binaries are in `dist/windows/`. The Windows runtime has not been run, and MSVC has not been tested here.
```
cmake -S . -B build -G "Visual Studio 17 2022" -DSTRATA_DEPS_DIR=<prefix>
cmake --build build --config Release
```
There is no native file dialog on Windows yet: type paths into the project manager fields.

## Presets and CI
`CMakePresets.json` defines `windows-msvc` and `windows-mingw`. The MinGW cross-build produced `StrataEditor.exe` and `StrataPlayer.exe`; MSVC, the Windows runtime, `run.bat`, and the CI workflow are still untested. CI can prove compilation, not that the app runs. There is no native Windows file dialog yet; export falls back to `<project>/Build/<name>`. Some tests use `/tmp` paths and need fixing for Windows.

## Portable Windows folder

After a MinGW cross-build, run:

```sh
./Scripts/package-windows.sh
```

It creates `dist/windows/StrataEngine-0.1.0/` with the editor, player, required
MinGW runtime DLLs, templates, resources, and licenses. This is a compile-level
artifact; it has not been executed on Windows.
