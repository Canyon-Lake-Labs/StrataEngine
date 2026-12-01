# Building on Windows
The CMake file has Windows branches for MSVC and MinGW. Both Windows CI compile jobs pass, and the MSVC job produces a portable zip artifact. The Windows runtime has not been executed on Windows hardware.
```
cmake -S . -B build -G "Visual Studio 17 2022" -DSTRATA_DEPS_DIR=<prefix>
cmake --build build --config Release
```
The editor and Hub use native Windows open/save/folder dialogs (`GetOpenFileNameW`, `GetSaveFileNameW`, `SHBrowseForFolderW`); manual path fields remain available as a fallback.

## Presets and CI
`CMakePresets.json` defines `windows-msvc` and `windows-mingw`. CI proves that the editor, Hub, and player compile and that the unit tests run under MSVC. CI can prove compilation, not that the app runs. The portable zip is uploaded as a build artifact and attached to the release.

## Portable Windows folder

After a MinGW cross-build, run:

```sh
./Scripts/package-windows.sh
```

It creates `dist/windows/StrataEngine-0.2.2/` with the editor, player, Hub, required
MinGW runtime DLLs, templates, resources, and licenses. This is a compile-level
artifact; it has not been executed on Windows.
