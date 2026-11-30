# Roadmap

## Phase 1 (this release)
Renderer, scene, assets, physics, Lua, audio, docking editor, Play/Pause/Stop, console, project manager, Test Chamber template, tests.

## Next
- SDK (planned, not started): templates, scripting API, importers, runtime export, C++/Lua modding, docs, and a separate game-runtime/output license before public game distribution. See [SDK.md](SDK.md).
- Build menu: standalone export is implemented and tested; add Windows packaging polish.
- Native file dialogs on Windows (Linux uses zenity/kdialog when present).
- Gizmo hardening: rotate/scale testing and snapping edge cases.
- Prefabs, animation, skeletal meshes, PBR materials.
- Script hot reload while playing and a script debugger.
- Automated UI tests and a CI matrix.
- Windows runtime verification (MinGW cross-compile already succeeds).
- FBX/glTF/GLB importers, thumbnails, dependency tracking, and reimport settings.
- Brush/CSG world editing beyond primitive objects.
