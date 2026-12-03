# Roadmap

## 0.3.13

- Debugger and profiler: call stacks, exception log, perf counters and timers, Scene Inspector, remote runtime inspection (done).

## 0.3.12

- **Asset Browser** window (Window menu): folder navigation, search, type and favorites filters, grid/list with texture thumbnails, drag source `STRATA_ASSET`, recents, favorites, tags and notes via `.meta` sidecars.
- Per-type import settings with reimport and changed-since-import detection.
- Model inspection for OBJ, glTF and GLB: meshes, materials, textures, skeletons, animations, bounds.
- Dependency and used-by tracking; validation, duplicate, missing-reference and unused-asset reports.
- Batch and folder import without overwriting existing files.
- 10 new unit tests (251 total).

## 0.3.11

- Game UI runtime, Lua bindings and UI Designer window.
- Next: TTF font loading, drag handles in the preview, UI prefabs.

## 0.3.10

- Physics queries/debug and navigation regions, obstacles, smoothing, nav-mesh rects and editor window.
- Next: wire interpolation into rendering; layer matrix and material UI; joints.

## 0.3.9

- Animation workspace, state machines, blend spaces, IK, retargeting.
- Next: connect poses to mesh skinning; IK/retarget panels.

## 0.3.8

- Material assets, variants, presets and previews; shader editor with highlighting, errors and live preview.
- Next: sample normal/AO/height/opacity maps in the lit shader; visual node editor.

## 0.3.7

- Frustum culling, tone-map selection, EV exposure, fog/LOD math.
- Next: wire height fog and LOD into the renderer; light probes as a first GI approximation; contact shadows, SSR, DoF.

## 0.3.6

- Component search, presets, copy/paste, reset and validation.
- Next: real runtime backing for audio listener, navigation agent, network identity and UI components, then add them.

## 0.3.5

- Script editor, debugger and hot reload; `Events` bus.
- Next: a loadable C module interface (see docs/scripting.md), UI and networking script APIs, true text folding.

## 0.3.4

- Editor UI: workspaces, preferences, shortcuts window, notifications, dockable bottom panels, searchable palette actions.

## 0.3.3

- Native character controller (six modes) with a debug view; templates moved off Lua controllers; StrataPlayer console; Team Create sync server/client; weapon self-hit and beam drawing fixes; headless playable-scene tests.

## 0.3.1 – 0.3.2

- Mesh colliders, joints, CCD, glTF/GLB import, particles, transform animation, grid navigation, Compile Game, Hub engine versions.

## 0.3.0

- Real ring-drag rotation gizmo with snapping and undo/redo; spot-light shadow maps, soft PCF, configurable shadow resolution and real render-quality presets; standalone splash and main menu, save/load/pause/settings/credits in StrataPlayer; player pointer capture and legacy-menu suppression.

## 0.2.0

- Hub, native updater, chapters, first-person player camera, mesh colliders, Source-style menus and 0.2.0 packaging.

## 0.1.0

Renderer, scenes, assets, physics, Lua, audio, docking editor, Play/Pause/Stop, console, project manager, templates, tests, and standalone export.

## Next

- Practical indirect lighting: irradiance volumes/light probes plus static lightmap baking, with an explicit fallback when unavailable. No GI is claimed in 0.3.0.
- Point-light shadow maps and HDR environment-map assets/reflections.
- Build the SDK described in [SDK.md](SDK.md): stable scripting API, importers, runtime export, C++/Lua modding, docs, and SDK terms for modding and source access.
- Finish Windows packaging and test the Windows runtime.
- Native Windows file dialogs.
- More gizmo testing and snapping edge cases.
- Done since 0.3.0: Lua timers/HUD/save variables, interaction (use key), glTF/GLB static meshes, native character controller.
- Character controller next steps: moving-platform velocity inheritance, crouch capsule resize with head-clearance check, ladders/swimming volumes.
- Team Create in the editor: presence, object locks and conflict prompts on top of the existing sync server.
- Prefab overrides, skeletal meshes and skinned animation.
- Script hot reload and a script debugger.
- UI tests and a CI build matrix.
- FBX importer, thumbnails, and reimport settings.
- Brush/CSG editing.
