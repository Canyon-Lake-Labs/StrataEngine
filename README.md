# Strata Engine

![Strata Engine by Canyon Lake Labs](Resources/Branding/strata-banner.svg)

*Original Canyon Lake Labs identity: two red/blue triangular strata wedges and a plain bold sans wordmark. Branding only; it says nothing about feature completeness. See [docs/branding.md](docs/branding.md).*

Strata Engine is a native C++20 game engine and editor by Canyon Lake Labs. It uses OpenGL 3.3, Dear ImGui (docking), Lua 5.4 scripting, a built-in physics solver and OpenAL audio. It is not a web app.

Status: Phase 1 (0.1.0). See [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md) for what works and what does not.

## Screenshots
![Strata Editor, Phase 1, Test Chamber](docs/images/editor-phase1.png)

*Real in-engine capture (`StrataEditor --screenshot`) on Linux with Mesa llvmpipe software GL, showing the Test Chamber template. This capture predates auto-selection on project open, so the Inspector reads "Nothing selected".*

![Strata Editor with first root object selected](docs/images/editor-phase1-selection.png)

*Same scene after the project-open change: the first root object (Sun) is selected and the Inspector shows its real Transform and Light properties. Software rendering; not representative of GPU performance.*

## Build (Linux)
```
cmake -S . -B build-make -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug \
  -DSTRATA_DEPS_DIR=/mnt/cll-storage-2/strata-deps/prefix \
  -DCMAKE_LIBRARY_PATH='/mnt/cll-storage-2/strata-deps/shared-libs;/mnt/cll-storage-2/strata-deps/prefix/usr/lib/x86_64-linux-gnu' \
  -DCMAKE_INCLUDE_PATH=/mnt/cll-storage-2/strata-deps/prefix/usr/include
cmake --build build-make -j4
```
The explicit dependency flags are required on this machine because the bundled X11
development libraries are in `strata-deps` rather than `/usr`. On a normal
desktop with `libx11-dev`/`libgl-dev`, omit them. Alternatively use
`cmake --preset linux-debug` and `cmake --build --preset linux-debug`.
Details: [docs/build-linux.md](docs/build-linux.md), [docs/build-windows.md](docs/build-windows.md).

CMake presets are provided (`cmake --preset linux-debug`, etc.; see [CMakePresets.json](CMakePresets.json)). The `linux-debug` preset uses this machine's local dependency prefix; CI uses `linux-system`. **Windows presets and the Windows CI jobs have not been run by us; the Windows runtime is unverified.**

## Standalone export
Editor: **Build > Export Standalone...** (or **Build & Run**). Headless: `StrataEditor --export-project <proj.strataproj> <destDir> [playerExe]`. The output holds the project file, `Assets/`, `StrataPlayer`, `run.sh` and `run.bat`; it does not need the editor. Verification details: [docs/verification.md](docs/verification.md).

## Run
```
./build-make/StrataEditor [project.strataproj] [--play] [--frames N] [--screenshot out.png]
./build-make/StrataPlayer <project.strataproj | scene.strscene> [--frames N]
./build-make/StrataTests
```
Templates: **Empty**, **Basic 3D**, **First-Person Prototype**, **Third-Person Prototype**, and **Strata Test Chamber**. Open `Templates/test_chamber/test_chamber.strataproj` directly or create one from the editor start screen.

## Docs
[ARCHITECTURE](ARCHITECTURE.md) · [ROADMAP](ROADMAP.md) · [SDK (planned)](SDK.md) · [branding](docs/branding.md) · [CHANGELOG](CHANGELOG.md) · [verification](docs/verification.md) · [editor](docs/editor.md) · [project format](docs/project.md) · [scripting](docs/scripting.md) · [runtime](docs/runtime.md)

## License
Original code is under CLL Derivative-AfterLicense 1.0; the project-specific license is [LICENSE](LICENSE), with scope in [NOTICE.md](NOTICE.md) and ownership in [COPYRIGHT.md](COPYRIGHT.md). Third-party components keep their own licenses: [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md), [LICENSE-NOTICES.md](LICENSE-NOTICES.md).
