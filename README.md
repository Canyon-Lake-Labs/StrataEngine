# Strata Engine

Strata Engine is a native C++20 game engine and editor by Canyon Lake Labs. It uses OpenGL 3.3, Dear ImGui (docking), Lua 5.4 scripting, a built-in physics solver and OpenAL audio. It is not a web app.

Status: Phase 1 (0.1.0). See [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md) for what works and what does not.

## Build (Linux)
```
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build-make -j4
```
Dependencies (GLFW, OpenAL, Lua, X11/GL dev packages) can be pointed at with `-DSTRATA_DEPS_DIR=...`. Details: [docs/build-linux.md](docs/build-linux.md), [docs/build-windows.md](docs/build-windows.md).

## Run
```
./build-make/StrataEditor [project.strataproj] [--play] [--frames N] [--screenshot out.png]
./build-make/StrataPlayer <project.strataproj | scene.strscene> [--frames N]
./build-make/StrataTests
```
Create a project from the "Strata Test Chamber" template in the editor's start screen, or open `Templates/test_chamber/test_chamber.strataproj`.

## Docs
[ARCHITECTURE](ARCHITECTURE.md) · [ROADMAP](ROADMAP.md) · [CHANGELOG](CHANGELOG.md) · [editor](docs/editor.md) · [project format](docs/project.md) · [scripting](docs/scripting.md) · [runtime](docs/runtime.md)

## License
Original code is under CLL-2.0 (see [COPYRIGHT.md](COPYRIGHT.md)). Third-party components keep their own licenses: [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md), [LICENSE-NOTICES.md](LICENSE-NOTICES.md).
