# Verification (Linux, this environment only)

Environment: Linux 7.0, g++ 15.2, CMake Unix Makefiles, Mesa llvmpipe (software GL 4.5), no audio device, X display `:1`.
Everything below was actually run. **Windows was cross-compiled but not run.**

## Configure, build, test
```
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug \
  -DSTRATA_DEPS_DIR=/mnt/cll-storage-2/strata-deps/prefix \
  -DCMAKE_LIBRARY_PATH='/mnt/cll-storage-2/strata-deps/shared-libs;/mnt/cll-storage-2/strata-deps/prefix/usr/lib/x86_64-linux-gnu' \
  -DCMAKE_INCLUDE_PATH=/mnt/cll-storage-2/strata-deps/prefix/usr/include
cmake --build build-make -j4
./build-make/StrataTests
```
Result: build succeeded with no warnings printed; `30 tests, 0 failed, 0 failed checks`
(26 earlier + 4 ProjectBuild tests). The same configuration is available as `cmake --preset linux-debug`.

## Editor screenshot / project open
```
DISPLAY=:1 ./build-make/StrataEditor <test_chamber.strataproj> --frames 5 --screenshot out.png
```
Result: "Opened scene 'Main' (21 objects)", screenshot written; the Inspector shows the first root object
(Sun) because project open selects the first root when nothing is selected. See `docs/images/`.

## Standalone export (headless)
```
./build-make/StrataEditor --export-templates /tmp/cli/t
./build-make/StrataEditor --export-project /tmp/cli/t/test_chamber/test_chamber.strataproj /tmp/cli/out
./build-make/StrataEditor --export-project /tmp/cli/t/test_chamber/test_chamber.strataproj ""   # rejected
cd /tmp/cli/out && DISPLAY=:1 ./run.sh --frames 5
```
Results: export produced `test_chamber.strataproj`, `Assets/`, `StrataPlayer`, `run.sh`, `run.bat`; the empty
destination was rejected with "destination directory is empty". `run.sh --frames 5` on `DISPLAY=:1` exited 0 in 7 of 8 runs; 1 run exited 1 (its log was not kept, so the cause
is not confirmed; this machine has the known intermittent X MIT-SHM BadValue error, and one exit-0 run did log it).
On `DISPLAY=:0` one run exited 1 with the MIT-SHM error. The exported folder was run from
its own location with no editor binary involved.

## Windows cross-compile (verified compile only)
```
docker run --rm debian:trixie ...  # MinGW-w64 GCC 14, CMake 3.31
cmake -S . -B build-win -G "Unix Makefiles" \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_BUILD_TYPE=Release -DSTRATA_BUILD_TESTS=OFF
cmake --build build-win -j4
```
Result: `build-win/StrataEditor.exe` and `build-win/StrataPlayer.exe` linked as PE32+ x86-64. The required `libgcc_s_seh-1.dll`, `libstdc++-6.dll` and `libwinpthread-1.dll` are placed in `dist/windows/` for a portable Win64 folder. This proves the source compiles/links with MinGW, **not** that the Windows GUI, OpenGL driver, audio, or launchers work.

## Not verified
- Windows runtime, `run.bat`, CreateProcess launch in Build & Run, MSVC, and the CI workflow (never executed).
- Clicking Build > Export Standalone / Build & Run in the live GUI (the shared function and CLI path were run;
  the menu handlers and zenity/kdialog folder picker were not driven interactively).
- Audio playback (no output device here).
