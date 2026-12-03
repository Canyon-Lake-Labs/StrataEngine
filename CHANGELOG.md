# Changelog

## 0.3.13

- **Profiler** window now shows draw calls, triangles, estimated texture memory, process memory, GPU frame time (n/a where timer queries are unsupported, e.g. WebGL), asset-load totals, and per-frame timers for physics, scripts and each script file, with a physics graph.
- **Script debugger:** breakpoint hits now show the full call stack; runtime script errors are collected in an exception log with Lua tracebacks and repeat counts.
- **Scene Inspector** window: object tree with filter, selected-object details, components and raw data.
- **Remote runtime inspection:** optional read-only HTTP/JSON server on loopback (`/stats`, `/errors`, `/scene`, `/object/<id>`), started from the Scene Inspector. Not available in the web build.
- 9 new unit tests (260 total).

## 0.3.12

- **Asset Browser** window (Window menu): folder navigation, search, type and favorites filters, grid/list with texture thumbnails, drag source `STRATA_ASSET`, recents, favorites, tags and notes via `.meta` sidecars.
- Per-type import settings with reimport and changed-since-import detection.
- Model inspection for OBJ, glTF and GLB: meshes, materials, textures, skeletons, animations, bounds.
- Dependency and used-by tracking; validation, duplicate, missing-reference and unused-asset reports.
- Batch and folder import without overwriting existing files.
- 10 new unit tests (251 total).

## 0.3.11

- UI system (`Engine/UI/UITools.*`, `UIDraw.*`): `.strataui` documents with canvas, panel, container, button, text, image, scroll view, input field, slider, checkbox, dropdown, progress bar and list widgets; anchors/pivots, horizontal/vertical/grid layout groups, responsive breakpoints, themes, fonts, easing animations and event bindings (emit/show/hide/toggle/play). 20 new tests.
- Lua: `UI.load/setText/getText/setValue/getValue/setChecked/isChecked/setVisible/isVisible/setItems/setSelected/play/fire/pointerOver`; widget `emit` bindings arrive via `Events.on`. Documents draw over the game in play mode and the player.
- UI Designer window (View > UI Designer): widget palette, hierarchy (reorder/duplicate/delete), inspector, theme/font/animation editors, validation, click-to-select live preview at preset or custom resolutions with an interactive mode. Sample: `Templates/UI/MainMenu.strataui`. Window build-checked only.
- Not done: custom TTF loading in the draw layer (fonts are metadata + size/bold); drag-to-move/resize handles in the preview.

## 0.3.10

- Physics (`Engine/Physics/PhysicsTools.*`): layer-masked raycasts, sphere/box casts, overlap queries, material presets, fixed-step interpolation helper and physics debug drawing (View > Physics Debug). Lua: `Scene.sphereCast`, `Scene.overlapSphere`. The character controller already filters by `collisionMask`/layer. 5 new tests.
- Navigation (`Engine/AI/Navigation.*`): weighted and blocked regions, dynamic obstacles, line of sight, path smoothing, rectangle nav-mesh merge, path cost. Lua: `Nav.smoothPath`, `Nav.hasLineOfSight`, `Nav.addRegion/removeRegion`, `Nav.addObstacle/removeObstacle`. 5 new tests.
- Navigation window (View > Navigation): bake, regions, obstacles, test path with viewport overlay (grid, blocked cells, regions, mesh rects, path). Build-checked only.
- Not done: the physics interpolator is not wired into the runtime renderer; no joints editor or layer-matrix UI.

## 0.3.9

- Animation workspace (View > Animation): timeline with keyframe add/drag/delete, Step/Linear/Smooth interpolation, scrubber and preview controls, events track, root motion, 1D/2D blend spaces, state machines (parameters, conditions, crossfade, exit time, live preview), `.animlib` libraries, and import/apply to the selected Animator.
- Core in `Engine/Animation/AnimationTools.*`: pose blending, event collection, two-bone IK, bone-map retargeting. 10 new unit tests.
- Skeletal animation is pose-level only (not wired to mesh skinning); IK and retargeting have no editor panel. The window is build-checked only.
- See `docs/animation.md`.

## 0.3.8

- Fix: black screen in the editor/web viewport. v0.3.7 placed the tone-map functions in the bloom-bright shader, where `uToneMapper` and `aces` are undefined, so the shader failed to compile. They now live in the post shader. Not verified here (no GL on the build machine); check on a real machine. The v0.3.7 release assets contain the bug.
- Material & Shader Editor (View menu):
  - `.strmat` material assets: albedo, metallic, roughness, emission, opacity, AO/normal/height strengths, UV scale/offset, 8 texture slots, 12 presets, variants, live CPU-rendered sphere preview, apply to / load from the selected object.
  - Shader editor: syntax highlighting, lint, driver compile-error parsing (NVIDIA/Mesa/ANGLE), templates, uniform sliders, live GL fullscreen preview, save/load.
  - Only albedo, emission, metallic, roughness, UV scale and the albedo map reach the lit shader. Other maps are stored but not sampled. No visual node editor.
  - See `docs/materials.md`. Logic is unit-tested; the ImGui/GL parts are build-checked only.

## 0.3.7

- Rendering:
  - Frustum culling of lit draws (Viewport > Render Settings > Frustum Culling). Meshes without valid bounds are never culled.
  - Tone mapping choice: ACES (default), Reinhard, Filmic, Linear. Saved in player settings. Exposure shown in EV stops.
  - New `Renderer/RenderMath` helpers with tests: fog modes and height fog, LOD selection with hysteresis (not yet wired into shaders or meshes).
  - `docs/rendering.md` records what is and is not implemented, plus a GI investigation (probes, irradiance volumes, lightmaps, voxel GI).
- Not added: global illumination, contact shadows, SSR, depth of field, volumetric fog, decals, water, terrain, occlusion culling.

## 0.3.6

- Component system:
  - The Add Component popup has a search box (matches names and aliases such as "sound" or "sun"), tooltips, and explains why a component is disabled (already present, folder, Rigidbody vs CharacterController).
  - Component presets: Static Prop, Physics Prop, Player, Point Light, Sun, Spot Light, Sound Emitter, Particles.
  - Right-click a component header: Copy Component, Paste Values, Reset, Remove. Add Component > Paste Component adds a copied component to another object.
  - Validation shown in the inspector (for example a Rigidbody with no collider, a Script with no file, a Joint without a Rigidbody).
- Not added: AudioListener, NavigationAgent, NetworkIdentity, UICanvas and UIElement components. The engine has no runtime for them yet. Static Body is Rigidbody with Is Static; the three light kinds are one Light component.

## 0.3.5

- Script editor:
  - Tabs, line numbers, Lua syntax highlighting, find/replace, autocomplete with snippets and templates, go to definition, find references, Format Document.
  - Error highlighting from the Lua compiler and warning highlighting from a lint pass, with a Problems list.
  - Breakpoints, watch expressions and a locals view. Play pauses at the end of the frame where a breakpoint was hit.
  - Fold markers for block navigation (the text itself is not collapsed).
- Hot reload: saving a script during play replaces its functions in running objects and keeps their data. A syntax error leaves the old code running.
- New `Events` script API (`Events.on`, `Events.off`, `Events.emit`). The script catalog now lists `Events` and `logError`.
- Notes on C++ extension modules are in `docs/scripting.md` (design only, not implemented).
- Fixed: the GDScript Rebuild check read an empty diagnostics list.

## 0.3.4

- Editor UI overhaul:
  - Restructured menu bar (File, Edit, View, Project, GameObject, Component, Window, Help), Play/Pause/Stop, a Build button and a workspace selector in the toolbar.
  - Ten workspace presets (General, Level Design, Scripting, Animation, Materials, Lighting, UI Design, Physics, Debugging, Multiplayer), saveable custom workspaces and Reset Layout. The active workspace is restored on start.
  - Persistent preferences (theme, accent, UI scale, snapping, panel visibility) in a Preferences window; searchable Keyboard Shortcuts window.
  - Notification toasts and history for warnings and errors.
  - Dockable Console, Output, Profiler (per-phase CPU frame times) and Build Log panels. Export, Compile Game and Build & Run write to the Build Log.
  - The command palette (Ctrl+Shift+P) also finds menu actions (Save, Undo, Play, Build, window toggles).

## 0.3.3

- Player movement: new native `CharacterController` component driven by `CharacterMotor`, a kinematic capsule using collide-and-slide in substeps of at most 1/120 s.
  - Handles step-up, ground snapping, slope limits, ceiling hits, coyote time, jump buffering, variable jump height, air jumps and a fall reset to the spawn point.
  - Modes: First Person, Third Person (collision-aware camera boom), Top Down, Free Fly, Spectator and Custom.
  - Every tuning value is in the Inspector.
- The First-Person and Third-Person templates use the native controller. The old Lua controllers (`fps_controller.lua`, `fps_camera.lua`, `third_person_camera.lua`) were removed.
- Arrow keys turn the camera (120°/s) as well as the mouse.
- Controller debug view:
  - Draws the capsule (green on the ground, yellow in the air), the ground probe, contacts, the ground normal, the wish direction and the velocity.
  - Shows a readout of velocity, grounded state, slope, wall/ceiling/step/snap flags, input, and frame and physics timing.
  - Turn it on per object with the Inspector's **Show Debug**, for every controller with **Debug > Controller Debug (all)**, or with `cl_showcontroller` in the console.
- StrataPlayer console (`` ` `` key):
  - Commands: `help`, `sv_cheats`, `noclip`, `noclip_speed`, `god`, `notarget`, `timescale`, `gravity`, `setpos`, `getpos`, `ent_list`, `ent_find`, `map`, `restart`, `cl_showfps`, `cl_showcontroller`, `quit`.
  - Cheat commands need `sv_cheats 1`.
  - `setpos` teleports the controller and resets its velocity and ground state.
- Editor console: `asset_list [filter]` and `asset_unused`.
- Weapons: a project setting (`weaponsEnabled`) turns weapons, the viewmodel and the crosshair off, and **Remove All Weapons From Scene** clears weapons from the open scene.
- Team Create (experimental):
  - `Tools/TeamCreate/server.mjs` serves a project folder through a token-protected loopback HTTP API, meant to run behind a tunnel.
  - `sync.mjs` pulls the project and keeps edits in sync both ways.
- Fixed weapon and use raycasts hitting the shooter's own body. `PhysicsWorld::Raycast` now takes an object to ignore.
- Fixed weapon beams not drawing in the editor Game View and in StrataPlayer: queued lines were discarded unless editor overlays were on.
- 165 tests passing, including:
  - 20 movement scenarios (stairs, ramps, slopes, corners, jumps near walls, doorways and more) at 20, 30, 144 and 240 fps.
  - A test that plays the shipped first- and third-person template scenes through `Runtime` with injected key presses at 30, 60 and 144 fps.

## 0.3.2

- Strata Hub: new Engines tab lists every published release, downloads and installs any version side by side, and can uninstall them.
- Strata Hub: each project can be opened with a chosen engine version (default: the version the project was saved with).
- Player: only the engine intro plays; the main menu and pause menu are left-aligned.
- Removed the "A Canyon Lake Labs Technology" tagline everywhere; the menu footer now shows the copyright line.
- Fixed Windows builds broken by the `near`/`far` macros.

## 0.3.1
- Player: "Strata Source" engine intro (two triangles connect, spin, zoom out, copyright at bottom right) before the project splash; skip with any key or `--no-intro`.
- Physics: real mesh colliders (static triangle BVH, dynamic convex hulls).
- Compile Game (Windows/Linux): packs assets into a `.pak`, precompiles Lua to bytecode, optional `game.dll`/`game.so` + launcher output; new Project Settings window. Not native-code compilation.
- Scripting: physics helpers (impulse/force/angular velocity/mass/parent), input edge events, `Scene.lookRay`, raycast hit point.
- Scripting: `Timer`, `Game.loadScene/quit`, persistent `Save` variables stored in `.strsave`, `Hud` drawing, audio volume/pitch/master volume.
- Entity I/O: Interactable objects fire `OnUse` when E is pressed while looking at them (`Runtime::Use`).
- glTF/GLB mesh import (static meshes).
- Physics: Joint component (ball, hinge, fixed, with limits); continuous collision for fast bodies (swept test against solid bodies).
- ParticleEmitter and Animator (transform keyframes) components, inspector support, Lua `emit`/`stopEmit`/`playAnimation`/`stopAnimation`/`isAnimating`.
- AI: grid navigation (`Nav.build/path/isBlocked/setBlocked`, A*).
- GDScript transpiler: `!=`, `!`, `&&`, `||`, `+=`/`-=`/`*=`/`/=`, `continue`, array `for` loops.
- 126 tests passing. Not done: skeletal animation, FBX, point-light shadows.

## 0.3.0
- Rotation gizmo now uses true angular mouse tracking around the selected ring (plane intersection in 3D, with an on-screen fallback for edge-on views), continuous unwrapped rotation, hover highlighting, local/global axes, angle snapping, and no start jump. Actual mouse drags, snap-on drag, and Undo/Redo were verified in the editor.
- Lighting: spot lights can now cast real perspective shadow maps; directional and spot shadow selection is automatic. Shadow map resolution (256-4096), bias, soft-shadow PCF radius and shadow softness are configurable. Light attenuation uses an inverse-square falloff with a smooth finite range window, and spot cone falloff is softened.
- Added actual render-quality presets (Very Low, Low, Medium, High, Ultra, Custom) in View > Quality and the player Settings screen. Presets change shadow resolution, PCF, SSAO, bloom, FXAA, sharpen and fog rather than labels only.
- StrataPlayer presentation (player only; the editor is unchanged): optional splash (Strata mark, engine name, "A Canyon Lake Labs Technology", configurable copyright/year; fade in/hold/out; any key or click skips; can be disabled) and a standalone main menu rendered over a live scene, with Continue, New Game, Load Game, Chapters (hidden when none), Settings, Credits and Quit.
- Added `.strsave` save files under `<project>/Saves/` (scene JSON plus player/camera pose). Esc opens a pause overlay (Resume, Save Game, Settings, Main Menu, Quit); F5 quicksaves. Save/load failures are shown on screen and logged.
- Added a player Settings screen (quality preset, shadows, shadow resolution, soft shadows, bloom, FXAA, SSAO, fog, fullscreen, VSync, window size, master volume when audio is available, mouse sensitivity) persisted per project in the user data directory.
- Added a Credits/About overlay (engine version, build config, Canyon Lake Labs attribution, third-party license note, project credits).
- Projects gain an optional `presentation` block (splash, menu, entries, chapters, credits, colors, music); older projects load with defaults. `StrataPlayer` gains `--no-splash` and `--no-menu`.
- Added `Input::SetMouseSensitivity` and `Window::SetWindowedSize`.
- Added `Tests/PresentationTests.cpp` (config parsing, save helpers, settings, quality presets).
- Fixed player pointer capture on New Game and prevented a scene's legacy MenuComponent from opening over the standalone StrataPlayer menu. Fixed `Window::SetCursorMode` to translate the portable 0/1/2 contract to GLFW constants.
- 99 tests passing.

## 0.2.8
- Ctrl+C no longer moves the editor camera down; the C camera-down key is ignored while Ctrl/Alt is held.
- Paste now preserves the exact copied transform instead of adding a side offset.
- Hierarchy drop targets are folders only; dropping onto a regular mesh no longer reparents and visually deforms the moved object.

## 0.2.7
- Added a native-window/File > Exit unsaved-work prompt: **Save before leaving?** with Save and Exit, Discard and Exit, and Cancel. It covers scene edits and dirty script-editor text.
- Viewport Tools is now brought above the Viewport content and clamped to the Viewport rectangle; Scene/Game tabs remain pinned at the top.
- Added executable/window logo assets (`Resources/Branding/strata.ico`) and a Windows icon resource for the editor, Hub and player.
- Windows editor/Hub/player now use the GUI subsystem, so launching them does not show a console window; updater batch helper runs hidden.
- Added a Windows NSIS installer via CPack, installing Strata Hub, Strata Editor, Strata Player, templates, resources and licenses with Start-menu shortcuts.

## 0.2.6
- Added scene-editor Copy/Paste buttons to Viewport Tools and a visible offset for pasted duplicates, so Ctrl+C/Ctrl+V are discoverable and the new object is easy to grab in the Scene Editor.

## 0.2.5
- Added **Hide Tooltips** in View and Viewport Tools; hides the RMB/WASD/Alt hint and hover tooltips.
- Added internal scene-editor copy/paste (Ctrl+C/Ctrl+V) plus Viewport Tools buttons. Paste creates fresh-UUID duplicate subtrees with a small visible offset; it never relocates the copied objects.
- Moved Viewport Tools to the Viewport top-right and clamped its floating window to the Viewport rectangle so it cannot sit above unrelated editor panels. Removed the forced bring-to-front behavior.
- Fixed first-person yaw/movement regression by using the body yaw written by mouse look instead of feeding camera world-forward back into the body every frame; input gating uses the current cursor rectangle.

## 0.2.4
- Fixed first-person movement regression: the controller now uses the player body yaw (which the camera script updates from mouse look) instead of feeding camera world-forward back into the body every frame. W is view-forward, S backward, A/D strafe, and arrow turning is not overwritten.
- Reordered the editor frame so the current ImGui cursor position is available to the gameplay input gate; the click that leaves the Game View can no longer fire a weapon or move the player.
- Regenerated the first-person controller script from the template source.

## 0.2.3
- Replaced the limited AABB physics with an original Box3D-inspired oriented-box solver: SAT manifolds, contact points, inertia, friction, restitution, warm starting, quaternion integration, sleeping, oriented raycasts and a static floor plane.
- Fixed first-person body rotation: the body yaw follows the camera world forward, W is always view-forward, A/D are view-right/left, and arrow turning is no longer overwritten by the camera script.
- Gameplay input now only reaches Lua/weapons while the running Game View is hovered and focused; clicking the editor UI cannot fire the gun or move the player.
- Scene Editor right-click look captures the cursor only while RMB is held over the Viewport and releases on release/tab change/focus loss.
- Added double-sided MeshRenderer rendering (no backface culling, no duplicated geometry), Alt uniform scaling in the scale gizmo, a smooth selection rim, optional sharpen, draggable Viewport Tools, and a real Show Colliders toggle.
- Moved Select/Block/Entity and Move/Rotate/Scale into the draggable top-left Viewport Tools palette.
- Guns now use project `.strweapon` assets (`Assets/Weapons`) with load/save, browser assignment, inspector reload, template examples and cached fallback values.
- 76 tests passing.

## Unreleased
- Input focus gating: `Input::SetGameplayBlocked`/`GameplayBlocked`. In the editor, gameplay input (keys, buttons, mouse delta, scroll) reaches Lua and weapons only while the Game View is hovered/focused and the window is focused; Hammer camera input and Tools overlay clicks are unaffected. StrataPlayer is never blocked. Input is restored on returning to the Game View and on Play/Stop.
- View-relative WASD in the first-person template and `TemplateBuilder` script: the whole body yaws with the view (forward is -Z at yaw 0), the camera only pitches locally. New `ViewMoveXZ` helper with a test.
- Scene Editor RMB look capture: starts only when the click begins over the Viewport; released on RMB up, leaving the viewport, tab change, Stop and window focus loss. No capture in Game View or the Player.
- `.strweapon` gun module: new `AssetKind::Weapon` (JSON, `format: "strweapon"`). Weapon definitions and stats now live in project assets (`Assets/Weapons/*.strweapon`; sources in `Templates/Weapons`). WeaponComponent has a `weaponAsset` path; scene values are a cached fallback if the asset is missing or invalid, and procedural fallback meshes are kept. Asset Browser can create/assign weapons; the Inspector has an asset field with Reload/Save buttons. Templates reference rifle, physgun and shotgun assets.
- MeshRenderer `doubleSided` option (Inspector > "Double Sided"; serialized and cloned, default off). Backface culling is disabled for that object's lit and shadow draws and it is skipped by the optional hull outline.
- Selection highlight: the lit shader adds an orange fresnel rim (`uSelection`) to selected objects. The inverted-hull outline is now off by default (Debug > Selection Outline) and is thinner. The viewmodel pass sets `uSelection=0`. The rim is added before SSAO is applied in post, so AO darkens it only inside occluded creases.
- Optional Sharpen toggle (View > Render Settings): a clamped 4-tap unsharp mask after FXAA. It is a post filter, not real anti-aliasing.
- Alt while dragging a Scale handle scales uniformly on all three axes about the pivot (works if Alt is pressed or released mid-drag; snapping applies to the dragged axis extent). New `ScaleDragRatio` / `UniformScaleFrom` math helpers with tests.
- Move/Rotate/Scale, Select/Block/Entity, Carve, Local/Global, Grid and Snap now live in a floating, draggable, closable "Viewport Tools" window over the Viewport (Window > Viewport Tools reopens and re-docks it to the corner). The main toolbar keeps Save/Undo/Redo/Play/Pause/Step and the view combo.
- "Show Colliders" toggle (collider/light gizmos) and a viewport help hint toggle.

## 0.2.2
- Screen-space ambient occlusion (SSAO) pass: view-space reconstruction from a sampleable HDR depth texture, derivative normals, 12-sample hemisphere kernel. Toggle and strength in View > Render Settings. It is screen-space only (not ray-traced): off-screen/hidden occluders are missed, there is no denoise blur, and it is skipped for sky, wireframe and the viewmodel.
- Added an original procedural shotgun viewmodel (`builtin:viewmodel_shotgun`) as weapon slot 3 in the first-person and test chamber templates.
- Hierarchy folders (`isFolder`, serialized), with New Folder, distinct styling and normal drag reparenting.
- Command palette (Ctrl+Shift+P, View menu). Play is now Ctrl+P.
- Simple prefabs: `.strprefab` files in Assets/Prefabs, create from selection, instantiate from browser/hierarchy. Plain copies; no link or overrides.
- View > Render Settings submenu (Shadows, Bloom, FXAA, Fog, Grid, Overlays).
- Tests for folder and prefab serialization.
- First-person template: player Rigidbody has `lockRotation`; scripts force body x/z rotation to 0 (body yaws only, camera does local pitch only), so older scenes stay upright too. Physics props still tumble.
- UI font: Arial Bold Italic (system font only) is the default when installed, with regular Arial/ImGui default fallback. Toggle at runtime via View > Bold Italic UI Font (editor) or the Hub About tab. The choice is not persisted between launches.
- Rotate gizmo is now three projected rings (one per axis) sized from object bounds.
- Scale gizmo handles sit at the real mesh/collider bounds faces; each face resizes independently with the opposite face held fixed. Move arrows lengthen for large objects.
- Console is a normal floating, draggable, resizable window (still `~`, never docked).
- Physics: targeted edge tipping for dynamic boxes resting on a static box with the center of mass past the edge. This is still an AABB solver, not a full convex rigid-body solver.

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
