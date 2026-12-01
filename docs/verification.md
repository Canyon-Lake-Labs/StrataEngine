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

Result: build succeeded. `99 tests, 0 failed, 0 failed checks`.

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

## Rotation gizmo (0.3.0)

The editor was launched on Xvfb with a selected cube and the Rotate tool. X11 XTest injected a real left-button drag from the left edge of the green Y ring around the ring. The Inspector changed from `0.000` to `-65.35` degrees Y while the ring stayed highlighted; the camera did not move. A drag starting away from the rings did not rotate the object. With Snap enabled at 15 degrees, the rotation update was logged as `raw=-65.356 deg=-60.000` and the object snapped to -60 degrees. Ctrl+Z restored `0.000`; Ctrl+Y restored `-65.35`. These are synthetic X11 mouse/keyboard events, not a human hand test, and they cover one cube in one camera view; sphere/imported/parented/odd-scale cases are still unverified by hand.

## Lighting and shadows (0.3.0)

The Test Chamber was opened with its Spot Light casting shadows and the Sun's shadow disabled. It rendered the spot pool on the floor through the new perspective spot-shadow path. Shadow resolution, bias, soft-shadow PCF and quality presets are covered by code paths and the preset unit test; visual comparison of very low through ultra was not captured.

## Player presentation (0.3.0)

`Tests/PresentationTests.cpp` covers presentation config parsing/defaults/repair, the splash alpha curve, visible menu entries, project backward compatibility, save sanitize/path/round-trip/list/delete and scene capture/apply, player settings/quality presets and render-quality presets: 99 tests, 0 failed.

The standalone player was launched on Xvfb over `Templates/first_person`. The splash rendered (fade-in frame captured), and with `--no-splash` the main menu rendered over the live scene with title, New Game, Load Game, Settings, Credits and Quit (Continue/Chapters hidden because no save/chapters). An X11 click on New Game loaded the first-person scene, hid the pointer for gameplay, and did not show a duplicate legacy menu. Esc opened the PAUSED overlay (Resume, Save Game, Settings, Main Menu, Quit) and restored the pointer. Settings, Load/Delete, Chapters and Credits were not each clicked through.

## Not tested

- The full player Load Game/delete/chapter/settings/credits flows and menu music.
- Fullscreen/window-size changes and VSync in a live player.
- Manual rotation on spheres, imported meshes, parented objects and non-uniform scales; local/global mode and pivot changes.
- Point-light shadows (not implemented), GI/lightmaps (not implemented).
- Windows runtime, `run.bat`, Build & Run launch, MSVC and CI.
- Audio playback (no audio device here).
- The Build menu and folder picker in the live UI.
- Scale gizmo and several interactive editor paths.
