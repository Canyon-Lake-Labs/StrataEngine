# Development Status — 0.2.3

## Working

- Linux build and the editor.
- `StrataTests`: 76 tests, 0 failed.
- Scene Editor and Game View tabs; Play switches to Game View and Stop returns to Scene Editor.
- Free-fly Scene camera (RMB look, WASD, Q/E vertical, Shift boost) and Hammer-style Block/Entity tools.
- HDR forward renderer with PBR/GGX materials, ACES tonemapping, bloom, FXAA, fog, sun/sky shading and shadow maps.
- PBR material controls in the Inspector.
- Source-style separate viewmodel pass with configurable FOV/transform.
- Configurable hitscan, projectile and physics-gun weapons with slots and a first-person HUD.
- Modular named viewmodel animation stages with interpolation, near thresholds, speed/return controls and a prebuilt raise option.
- Rigid-body angular velocity, tilt/yaw/roll integration and rotation locking.
- Data-driven game menu with a Strata default shell, custom buttons/actions, and standalone Game View overlay.
- Built-in Lua and GDScript-style script editor, starter file creation, and translation check.
- Lua object scripts, GDScript-to-Lua scripts, and collision callbacks.
- First-person template now uses a player-parented camera, visible start platform, void fall respawn, and no infinite floor. Third-person template also uses a visible start platform and no infinite floor.
- MeshCollider and six-sided scale handles; move gizmo uses arrowheads.
- Chapter metadata, chapter menu entries, and EndChapter/LoadScene entity I/O transitions.
- Project templates: Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, Strata Test Chamber, and GDScript Starter.
- VMF brush/entity import, axis-aligned CSG carve, visgroups, entity I/O triggers/outputs, orthographic construction grids, FGD class parsing and displacement/terrain surfaces.
- Strata Hub project launcher with Windows launch/reveal and native Windows file dialogs.
- SSAO screen-space ambient occlusion, HDR depth texture, draggable console, command palette, hierarchy folders, simple prefabs, and original procedural shotgun.
- In-app update download + staged installer for Windows and Linux; no PowerShell/curl/wget runtime dependency.
- Arial UI font when installed, with the built-in ImGui font as the fallback.
- Standalone project export, including `run.sh`/`run.bat`.
- Windows MinGW-w64 cross-compile. The editor, player, and Hub link as PE32+ binaries when the Windows toolchain is available.

## Not finished

- Windows runtime has not been run on Windows hardware. MSVC and MinGW compile jobs pass; the portable Windows zip is produced by CI.
- No audio device was available here, so playback was not heard. The no-device path works.
- The Build menu, folder picker and Build & Run launch have not been clicked through in the UI. The export code and CLI were tested.
- Rotate and scale gizmos need more testing.
- Hierarchy drag-and-drop, Create Child, browser rename/delete and console tab completion have not been tried by hand.
- Display `:0` hits an X MIT-SHM `BadValue`; `:1` works. It appeared once on `:1`.
- Physics is an original Box3D-inspired oriented-body solver; it is not a full Box3D port (no CCD, joints, vehicles, cloth, multithreading).
- Imports cover built-in meshes and OBJ. FBX, glTF, GLB, thumbnails and dependency tracking are not implemented.
- VMF import is brush-bounds/point-entity level; full BSP/VVIS/VRAD, general polygon CSG, Source displacement sewing/painting, full FGD keyvalue tool schemas, full entity I/O graphs, and lightmap baking are still not implemented. Axis-aligned CSG carve, visgroups, basic entity I/O, orthographic grids, FGD class lists, and height-field terrain surfaces are implemented.
- GDScript is a translated common subset, not a full Godot-compatible VM.
