# Development Status — 0.3.13

## Working

- Linux build, editor, Hub and standalone player.
- **Editor UI (0.3.4):** 10 workspace presets plus custom workspaces, persistent preferences, Keyboard Shortcuts window, notification toasts/history, dockable Console/Output/Profiler/Build Log, and a command palette that also runs menu actions. The logic behind these is unit-tested; the windows themselves have not been click-tested on this display-less build machine.
- **UI (0.3.11):** `.strataui` widgets, layouts, breakpoints, themes, animations, events, Lua `UI` API, UI Designer window with live preview. Logic and Lua events unit-tested; window and GL drawing build-checked only; custom TTFs not loaded.
- **Debugger & Profiler (0.3.13):** call stacks at breakpoints, script exception log with tracebacks, perf counters (draw calls, triangles, texture/process memory, asset loads), per-script/physics/scripts timers, Scene Inspector, loopback HTTP/JSON remote inspection. Logic and the loopback server round trip are unit-tested; ImGui windows and the GPU timer query are build-checked only (GPU time unavailable on WebGL; outline pass triangles not counted).
- **Asset Browser (0.3.12):** folder tree, search, type/favorite filters, grid/list with texture thumbnails, inspector with per-type import settings and reimport, model inspection (meshes/materials/textures/skins/animations for OBJ/glTF/GLB), dependencies, validate/duplicate/missing/unused reports, batch import, recents, delete. Logic unit-tested; window and thumbnails build-checked only.
- **Physics/Navigation (0.3.10):** masked ray/shape casts, overlaps, material presets, debug draw; nav regions, obstacles, smoothing, mesh rects, Navigation window. Logic unit-tested; window and overlay build-checked only; interpolator not wired into the renderer.
- **Animation (0.3.9):** timeline/keyframes/events, blend spaces, state machines with live preview, IK, retargeting, `.animlib` libraries; logic unit-tested, window build-checked only; not wired to mesh skinning. See docs/animation.md.
- **Materials & shaders (0.3.8):** `.strmat` assets, presets, variants, CPU preview, shader editor with highlighting/lint/error parsing/GL preview. Logic is unit-tested; the window and GL preview are build-checked only. Normal/AO/height/opacity maps are stored but not sampled; no node editor. Also fixes a tone-map shader placement bug that blacked out the viewport (unverified here). See docs/materials.md.
- **Rendering (0.3.7):** frustum culling, tone-map selection and EV readout. The math is unit-tested; the GL changes compile on native and web but were not visually checked on this display-less build machine. No GI, SSR, DoF, volumetric fog, decals, water, terrain or occlusion culling. See docs/rendering.md.
- **Component system (0.3.6):** searchable Add Component, presets, copy/paste, reset and validation. The logic is unit-tested; the inspector popups and context menu have not been click-tested on this display-less build machine. No AudioListener, NavigationAgent, NetworkIdentity or UI components yet.
- **Script editor (0.3.5):** tabs, highlighting, autocomplete, find/replace, go to definition/references, formatting, lint, breakpoints, watches, hot reload and the `Events` bus. The logic, the debugger backend and hot reload are unit-tested. The editor window itself (caret alignment, gutter clicks, popup placement, the break-hit pause, Save during play) has not been click-tested on this display-less build machine and needs checking on Windows/Linux. Fold markers are navigation only. C++ modules are not implemented.
- `StrataTests`: **260 tests, 0 failed, 0 failed checks**.
- **Character controller (0.3.3):**
  - Native `CharacterController` + `CharacterMotor`: capsule collide-and-slide in substeps of at most 1/120 s, with step-up, ground snap, slope limit, ceiling hits, coyote time, jump buffer, variable jump, air jumps and fall reset.
  - Six modes: First Person, Third Person, Top Down, Free Fly, Spectator, Custom.
  - The first- and third-person templates use it.
  - Tests cover 20 movement scenarios at 20/30/144/240 fps, and headless play of both template scenes through `Runtime` with injected key presses at 30/60/144 fps.
- Controller debug view (capsule, probe, contacts, normals, wish direction, velocity, text readout) in the editor Game View and StrataPlayer.
- StrataPlayer console with cheat-gated commands (`noclip`, `god`, `timescale`, `setpos`, `map`, ...).
- Editor console `asset_list` / `asset_unused`.
- Physics: Joint component (ball, hinge with optional angle limits, fixed), continuous collision for fast bodies, and mesh colliders (static triangle BVH, dynamic convex hulls).
- glTF/GLB static mesh import.
- Scene Editor and Game View tabs; Play switches to Game View and Stop returns to Scene Editor.
- Free-fly Scene camera (RMB look, WASD, Q/E vertical, Shift boost) and Hammer-style Block/Entity tools.
- HDR forward renderer with PBR/GGX materials, ACES tonemapping, bloom, FXAA, fog, sun/sky shading, SSAO, directional shadows and spot-light shadows. Shadow resolution, bias and soft-shadow PCF are configurable.
- Render-quality presets (Very Low, Low, Medium, High, Ultra, Custom) that change real render settings. The standalone Settings screen also exposes quality, shadow resolution, soft shadows and the individual graphics toggles.
- PBR material controls in the Inspector.
- Source-style separate viewmodel pass with configurable FOV/transform.
- Configurable hitscan, projectile and physics-gun weapons with slots and a first-person HUD.
- Modular named viewmodel animation stages with interpolation, near thresholds, speed/return controls and a prebuilt raise option.
- Rigid-body angular velocity, tilt/yaw/roll integration and rotation locking.
- **Rotation gizmo:** three projected rings (X red, Y green, Z blue) around the pivot. Dragging tracks the pointer's angle around the ring plane with continuous unwrapped rotation and an edge-on screen fallback. Hover highlight, local/global modes, angle snapping, undo/redo and live Inspector updates work. Clicking away from the rings does not rotate.
- Legacy data-driven in-scene Game Menu component for the editor Game View.
- Built-in Lua and GDScript-style script editor, starter file creation, and translation check.
- Lua object scripts, GDScript-to-Lua scripts, and collision callbacks.
- The first- and third-person templates use the native character controller, which drives "Main Camera". Both have a visible start platform, fall reset to spawn, pointer capture in standalone play, and no infinite floor.
- MeshCollider and six-sided scale handles; move gizmo uses arrowheads.
- Chapter metadata, chapter menu entries, and EndChapter/LoadScene entity I/O transitions.
- Project templates: Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, Strata Test Chamber, and GDScript Starter.
- VMF brush/entity import, axis-aligned CSG carve, visgroups, entity I/O triggers/outputs, orthographic construction grids, FGD class parsing and displacement/terrain surfaces.
- Strata Hub project launcher with update checks and native file dialogs.
- Draggable/resizable console, command palette, hierarchy folders, simple prefabs, and original procedural shotgun.
- In-app update download + staged installer for Windows and Linux; no PowerShell/curl/wget runtime dependency.
- Arial UI font when installed, with the built-in ImGui font as the fallback. A separate large Arial face is used for splash/menu titles when available.
- Standalone project export, including `run.sh`/`run.bat`.
- Windows MinGW-w64 cross-compile. The editor, player, and Hub link as PE32+ binaries when the Windows toolchain is available.
- Unsaved-work prompt on window close and File > Exit (Save and Exit, Discard and Exit, Cancel).
- Windows GUI subsystem and app icon/NSIS installer packaging from prior releases.

## Standalone player presentation (0.3.0)

- Splash before the menu: original Strata mark, engine name, configurable copyright/year, fade in/hold/out, skip input, and a disable switch. It is only used by `StrataPlayer`.
- Main menu rendered over a live scene with a slow camera sway and animated motes: Continue (only when a valid save exists), New Game, Load Game, Chapters (only when configured), Settings, Credits, Quit. Add-ons is absent because there is no add-on system.
- Continue loads the newest valid save. Load Game lists names/timestamps and supports load/delete with confirmation. New Game loads the project start scene.
- `.strsave` files under `<project>/Saves/` store the scene document plus Player and primary-camera pose. Not captured: Lua variables, physics internals, audio playback, pending entity I/O.
- Pause overlay on Esc (Resume, Save Game, Settings, Main Menu, Quit); F5 quicksaves. Pointer capture is enabled on game start and released for menus/pause/settings.
- Player Settings: quality preset, shadows, shadow resolution, soft shadows, bloom, FXAA, SSAO, fog, fullscreen, VSync, window size, master volume (when an audio device exists) and mouse sensitivity. Settings persist per project.
- Credits/About overlay: engine version, build configuration, Canyon Lake Labs attribution, copyright, third-party license note and project credits.
- Data-driven optional `presentation` block in the project file (splash, menu entries/labels/order, colors, background scene/camera, music, chapters, credits). Older projects load with defaults. `--no-splash` and `--no-menu` are supported.

## Partially implemented / experimental

- Spot-light shadows and soft PCF are implemented. Point-light shadows are not; point lights still light surfaces without a shadow map.
- Lighting is improved direct lighting plus SSAO. **There is no global-illumination, irradiance-volume, light-probe, lightmap-baking or screen-space indirect-lighting implementation yet.** The renderer does not claim real-time GI.
- HDR sky/environment lighting exists as procedural sky colors and an environment-intensity control; HDR environment-map assets and environment reflections from imported cubemaps are not implemented.
- CPU particles (`ParticleEmitter`) and transform keyframe animation (`Animator`) exist. Volumetric fog, depth of field, motion blur, SSR, decals and water are not implemented.
- The player shell was click-tested for New Game and the pause overlay on Linux. Load/Delete, Chapters, Settings and Credits were not each clicked through in this environment, although their helpers are unit-tested.
- Menu music only plays when an audio device is present and the clip loads; otherwise a warning is logged.

## Not finished

- This build machine has no display, so the 0.3.3 controller was checked here by tests rather than by playing in a window. The tests run the real template scenes through `Runtime` with key events. The team runs windowed play on Windows and Linux desktops.
- Team Create is a file-sync server and client (`Tools/TeamCreate`). There is no in-editor presence, locking or conflict UI yet; the last write wins.
- No audio output device was available here, so playback was not heard. The no-device path works.
- GI/lightmap baking, HDR env maps, point shadows, volumetric fog, SSR, DOF, motion blur, decals and water remain roadmap items.
- The editor still needs material/asset thumbnails, a fully searchable hierarchy, and broader UI click-testing.
- Bottom panels for Debugger, Asset Import and Animation Timeline do not exist yet. Output/Profiler/Build Log visibility is per-session (their docking position is saved). The Profiler shows CPU time only, not GPU time.
- The Build menu, folder picker and Build & Run launch have not been clicked through in the UI. The export code and CLI were tested.
- Scale gizmo and several interactive editor paths still need broader manual testing.
- Physics is an original Box3D-inspired oriented-body solver, not a full Box3D port. It has no vehicles, cloth or multithreading.
- Imports cover built-in meshes, OBJ and static glTF/GLB. FBX, skinned meshes, thumbnails and dependency tracking are not implemented.
- VMF import is brush-bounds/point-entity level; full BSP/VVIS/VRAD, general polygon CSG, Source displacement sewing/painting, full FGD keyvalue tool schemas, full entity I/O graphs, and lightmap baking are still not implemented. Axis-aligned CSG carve, visgroups, basic entity I/O, orthographic grids, FGD class lists, and height-field terrain surfaces are implemented.
- GDScript is a translated common subset, not a full Godot-compatible VM.
