# Test results

Run on Linux 7.0, g++ 15.2, CMake, Mesa llvmpipe OpenGL 4.5, with no audio device. Display was `:1`. Windows was cross-compiled but not run.

## Build and tests

```sh
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug \
  -DSTRATA_DEPS_DIR=/mnt/cll-storage-2/strata-deps/prefix \
  -DCMAKE_LIBRARY_PATH='/mnt/cll-storage-2/strata-deps/shared-libs;/mnt/cll-storage-2/strata-deps/prefix/usr/lib/x86_64-linux-gnu' \
  -DCMAKE_INCLUDE_PATH=/mnt/cll-storage-2/strata-deps/prefix/usr/include
cmake --build build-make -j4
./build-make/StrataTests
```

Result: build succeeded. `55 tests, 0 failed, 0 failed checks`.

## Editor and runtime

```sh
DISPLAY=:1 ./build-make/StrataEditor Templates/test_chamber/test_chamber.strataproj \
  --frames 5 --screenshot /tmp/editor.png
```

The editor opened the scene, selected the first root object and wrote the screenshot.

```sh
DISPLAY=:1 ./build-make/StrataEditor Templates/test_chamber/test_chamber.strataproj \
  --play --frames 60
DISPLAY=:1 ./build-make/StrataPlayer Templates/test_chamber/test_chamber.strataproj --frames 30
```

Both ran. Play logged the Lua scripts and collision callbacks, then restored the scene on Stop.

## Standalone export

```sh
./build-make/StrataEditor --export-templates /tmp/cli/t
./build-make/StrataEditor --export-project /tmp/cli/t/test_chamber/test_chamber.strataproj /tmp/cli/out
./build-make/StrataEditor --export-project /tmp/cli/t/test_chamber/test_chamber.strataproj ""
cd /tmp/cli/out && DISPLAY=:1 ./run.sh --frames 5
```

The export wrote the project, `Assets/`, player, `run.sh` and `run.bat`. The empty destination was rejected. The exported player ran without the editor. One run out of eight exited 1; no log was kept, so that failure is unresolved. It may be the X MIT-SHM issue, but that has not been confirmed.

## Windows cross-compile

```sh
# Debian container with g++-mingw-w64-x86-64-posix
cmake -S . -B build-win -G "Unix Makefiles" \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_BUILD_TYPE=Release -DSTRATA_BUILD_TESTS=OFF
cmake --build build-win -j4
```

`StrataEditor.exe` and `StrataPlayer.exe` linked as PE32+ x86-64. `libgcc_s_seh-1.dll`, `libstdc++-6.dll` and `libwinpthread-1.dll` are included in `dist/windows/`. This proves the code compiles and links with MinGW; it does not prove the Windows window, OpenGL, audio, or launchers work.

## Not tested

- Windows runtime, `run.bat`, Build & Run launch, MSVC, and CI.
- Audio playback.
- The Build menu and folder picker in the live UI.
- Rotate/scale gizmos and several interactive editor paths.
