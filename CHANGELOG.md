# Changelog

## 0.2.1
- Added Windows Hub launch/reveal paths and native Windows open/save/folder dialogs.
- Added in-app Update Now: downloads the matching release asset, verifies/extracts it, and launches a staged installer that replaces the portable folder and restarts the app.
- Added Arial as the preferred UI font when installed; the prior ImGui default remains the fallback.
- Added Hub to the Windows portable package script.

## 0.2.0
- Added Strata Hub project launcher, native updater, FGD class parsing, terrain/displacement surfaces, and mesh colliders.
- Added Source-style scene/game views, first-person player camera, void fall respawn, chapter metadata/menu entries, entity I/O scene transitions, and six-sided scale handles with arrow move handles.
- Added modular viewmodel animation stages, physics angular motion, menu scripting, and VMF/CSG/visgroup tooling from the previous pass.
- Moved the updater to native WinHTTP on Windows and OpenSSL sockets on Linux; no PowerShell/curl/wget process.
- Bumped project/build version to 0.2.0.

## 0.1.0 - Phase 1
- Added renderer, scene/serialization, assets/projects, physics, Lua scripting, audio, runtime.
- Added ImGui docking editor, console, project manager, themes, undo/redo, Play/Pause/Stop.
- Added Strata Test Chamber template, StrataPlayer, C++ tests, screenshot capture flag.
- Added standalone export (ProjectBuild, Build menu, --export-project), first-root selection on project open, CMake presets, CI workflow, verification docs.
