# Strata Engine

![Strata Engine by Canyon Lake Labs](Resources/Branding/strata-banner.svg)

Strata Engine is a native C++20 game engine and editor from Canyon Lake Labs. It uses OpenGL 3.3, GLFW, Dear ImGui, Lua 5.4, OpenAL and a Box3D-inspired custom rigid-body solver.

Version 0.3.10 is the current release. [Development status](DEVELOPMENT_STATUS.md) lists what works and what still needs work.

## Screenshots

![Strata Editor, Test Chamber](docs/images/editor-phase1.png)

*Captured before auto-selection was added, which is why the Inspector is empty. Rendered with Mesa software OpenGL.*

![Strata Editor with the Sun selected](docs/images/editor-phase1-selection.png)

*The Sun selected after opening the Test Chamber. The Inspector shows its transform and light settings.*

## Build

```sh
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug \
  -DSTRATA_DEPS_DIR=/mnt/cll-storage-2/strata-deps/prefix \
  -DCMAKE_LIBRARY_PATH='/mnt/cll-storage-2/strata-deps/shared-libs;/mnt/cll-storage-2/strata-deps/prefix/usr/lib/x86_64-linux-gnu' \
  -DCMAKE_INCLUDE_PATH=/mnt/cll-storage-2/strata-deps/prefix/usr/include
cmake --build build-make -j4
```

Those dependency flags are for this machine, where the X11 and GL development files sit in `strata-deps`. On a normal desktop with `libx11-dev` and `libgl-dev`, leave them out. `cmake --preset linux-debug` and `cmake --build --preset linux-debug` also work here.

See [Linux build](docs/build-linux.md) and [Windows build](docs/build-windows.md). Windows MSVC and MinGW compile jobs pass in CI and produce a portable zip plus an NSIS installer. The Windows runtime has not been executed on Windows hardware.

## Export a project

In the editor, use **Build > Export Standalone...** or **Build & Run**. From a terminal:

```sh
StrataEditor --export-project <project.strataproj> <destination> [player]
```

The export contains the project, `Assets/`, the player, `run.sh` and `run.bat`. It runs without the editor. Details are in [verification](docs/verification.md).

## Run

```sh
./build-make/StrataEditor [project.strataproj] [--play] [--frames N] [--screenshot out.png]
./build-make/StrataPlayer <project.strataproj | scene.strscene> [--frames N] [--no-splash] [--no-menu]
./build-make/StrataTests
```

Templates: Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, and Strata Test Chamber. You can open `Templates/test_chamber/test_chamber.strataproj` directly or create a project from the start screen.

## Player presentation

For projects, StrataPlayer shows an optional splash and a main menu (Continue, New Game, Load Game, Chapters, Settings, Credits, Quit) over a live scene. Esc pauses and F5 quicksaves into `<project>/Saves/*.strsave`. Everything is configured by the optional `presentation` block in the project file; see [Runtime](docs/runtime.md#player-presentation). The editor does not show the splash or menu. The main menu, New Game and pause overlay were click-tested on Linux; see [Test results](docs/verification.md).

## Player movement

The First-Person and Third-Person templates use the native `CharacterController`, a capsule with stairs, slopes, coyote time, jump buffering and six camera modes. Turn on its debug view with **Show Debug** in the Inspector, **Debug > Controller Debug (all)**, or `cl_showcontroller` in the StrataPlayer console (`` ` ``). See [Runtime](docs/runtime.md#character-controller).

## Editor highlights

Hierarchy folders, a Ctrl+Shift+P command palette, simple `.strprefab` prefabs (plain copies, no overrides), real rotation-ring dragging with snapping and Undo/Redo, View > Quality and Render Settings, spot-light shadows, and an original procedural shotgun on weapon slot 3. A floating Viewport Tools palette holds the transform/tool controls, and Alt while dragging a Scale handle scales uniformly. Selected objects get an orange rim, and meshes can be marked Double Sided. Gameplay input is gated to the focused Game View, WASD is view-relative, RMB captures the cursor in the Scene Editor viewport, and weapons are defined by `.strweapon` project assets. See [Editor](docs/editor.md).

## Docs

[Contributors](CONTRIBUTORS.md) · [Architecture](ARCHITECTURE.md) · [Roadmap](ROADMAP.md) · [SDK plan](SDK.md) · [Branding](docs/branding.md) · [Changelog](CHANGELOG.md) · [Test results](docs/verification.md) · [Editor](docs/editor.md) · [Project format](docs/project.md) · [Scripting](docs/scripting.md) · [Runtime](docs/runtime.md)

## Contributors

**Discovore** ([@discovore](https://github.com/discovore)) and Canyon Lake Labs. See [CONTRIBUTORS.md](CONTRIBUTORS.md).

## License

The original code uses the [CLL Derivative-AfterLicense 1.0](LICENSE). You can publish and sell compiled games made with Strata; credit “Made with Strata Engine by Canyon Lake Labs.” Engine source, the editor, the SDK and standalone runtime distribution are not included in that permission. Scope is defined in [NOTICE.md](NOTICE.md) and ownership in [COPYRIGHT.md](COPYRIGHT.md). Third-party code keeps its own licenses: [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md) and [LICENSE-NOTICES.md](LICENSE-NOTICES.md).
