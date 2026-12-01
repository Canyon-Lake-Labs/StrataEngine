# Architecture

Code lives in the `strata::` namespace and builds into `strata_engine`, which is linked by `StrataEditor`, `StrataPlayer` and `StrataTests`.

| Directory | Role |
|---|---|
| Engine/Core | Math, logging, time, JSON helpers, filesystem, jobs, UUIDs |
| Engine/Platform | GLFW window, input, OS paths |
| Engine/Renderer | OpenGL renderer: lit pass, directional/spot shadow maps, quality presets, sky, grid, outline, picking, framebuffers |
| Engine/Scene | Game objects, transform hierarchy, scenes, `.strscene` JSON, snapshots |
| Engine/Components | Mesh, camera, light, rigidbody, box/sphere collider, audio, script |
| Engine/Assets | Mesh/texture/audio/script cache, OBJ loader, projects |
| Engine/Physics | Fixed-step bodies, colliders, raycasts, collision events |
| Engine/Audio | OpenAL playback, reports when no device is present |
| Engine/Scripting | Lua host and object/input/scene bindings |
| Engine/Runtime | Play mode physics/scripts/audio, plus PlayerShell presentation (splash, menu, pause, saves, settings) and save-game serialization |
| Engine/Editor | ImGui panels, console, project manager, templates |
| Engine/App | `EditorMain` and `PlayerMain` |

The editor owns a `Scene`. Play mode stores a JSON snapshot, runs `Runtime::Update`, and Stop restores the snapshot. Undo/redo uses the same snapshots. `StrataPlayer` in a project runs a separate `PlayerShell` presentation layer; the editor never loads the splash or startup menu. The scene format remains backward compatible, and the optional project `presentation` block defaults when absent.
