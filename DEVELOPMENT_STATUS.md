# Development Status (0.1.0, Phase 1)

## Verified in this environment (Linux, g++ 15.2, llvmpipe GL 4.5)
- Full build succeeds; `StrataTests`: 26 tests, 0 failed.
- `StrataEditor` opens a real window and renders the Test Chamber (lit meshes, shadows, sky, ImGui dock layout). Verified by an in-engine screenshot (`--screenshot`).
- Play/Stop with snapshot restore, Lua scripts, and collision callbacks ran headlessly (`--play --frames N`).
- `StrataPlayer` loads and runs a project.
- `--export-templates` writes both templates.

## Known gaps
- Windows build and Windows-specific code paths are not verified; there is no native file dialog on Windows.
- No audio output device in the test environment; the audio fallback path was exercised, real playback was not.
- The Build menu is a stub and reports "not implemented".
- Rotate/scale gizmos have had limited testing.
- Interactive UI paths (drag-and-drop in the hierarchy, Create Child, browser rename/delete, the console's Tab completion, and so on) have not been exercised by a person.
- On DISPLAY :0 here, X MIT-SHM raises a BadValue error; DISPLAY :1 works. It also appeared once, intermittently, on :1.
- Physics is a simple custom solver, not a production engine.
