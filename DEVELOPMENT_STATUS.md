# Development Status (0.1.0, Phase 1)

## Verified in this environment (Linux, g++ 15.2, llvmpipe GL 4.5)
- Full build succeeds; `StrataTests`: 30 tests, 0 failed.
- `StrataEditor` opens a real window and renders the Test Chamber (lit meshes, shadows, sky, ImGui dock layout). Verified by an in-engine screenshot (`--screenshot`).
- Play/Stop with snapshot restore, Lua scripts, and collision callbacks ran headlessly (`--play --frames N`).
- `StrataPlayer` loads and runs a project.
- `--export-templates` writes both templates.
- `StrataEditor --export-project` produced a standalone folder whose `run.sh` launched the exported player (see docs/verification.md).
- Opening a project selects the first root object.

## Known gaps
- Windows **MinGW-w64 GCC 14 cross-compile succeeds** (PE32+ editor/player in `dist/windows/`). Windows runtime, MSVC, and the native Windows file dialog are not verified.
- No audio output device in the test environment; the audio fallback path was exercised, real playback was not.
- Build > Export Standalone / Build & Run are implemented and unit-tested (copy logic) and exercised once via the CLI on Linux; the menu items themselves, the native folder dialog, and Build & Run's process launch have not been exercised by a person. Windows export/launch (`run.bat`, CreateProcess) is unverified.
- The CI workflow and MSVC/Windows presets have not been executed by us. The local MinGW cross-build has been executed.
- Rotate/scale gizmos have had limited testing.
- Interactive UI paths (drag-and-drop in the hierarchy, Create Child, browser rename/delete, the console's Tab completion, and so on) have not been exercised by a person.
- On DISPLAY :0 here, X MIT-SHM raises a BadValue error; DISPLAY :1 works. It also appeared once, intermittently, on :1.
- Physics is a simple custom solver, not a production engine.

- Asset import supports geometry primitives and OBJ; FBX/glTF/GLB, thumbnail generation and full dependency tracking are not implemented.
- Brush/CSG world editing and light baking are not implemented; primitive world building is functional.
