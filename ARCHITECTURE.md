# Architecture

All code is in the `strata::` namespace and built into the static library `strata_engine`, linked by three executables: `StrataEditor`, `StrataPlayer`, `StrataTests`.

| Directory | Responsibility |
|---|---|
| Engine/Core | Math (column-major Mat4, Quat), Log, Time, JSON helpers |
| Engine/Platform | Window (GLFW), Input, filesystem helpers |
| Engine/Renderer | GL 3.3 renderer: lit pass, shadow map, sky, grid, selection outline, line overlays, picking, framebuffers |
| Engine/Scene | GameObject, Transform, Scene, `.strscene` JSON serialization, snapshots |
| Engine/Components | MeshRenderer, Camera, Light, Rigidbody, Collider, AudioSource, Script |
| Engine/Assets | AssetManager (meshes/textures/audio/scripts), OBJ loader, Project (`.strataproj`) |
| Engine/Physics | Fixed-step rigid body solver, colliders, raycasts, collision events |
| Engine/Audio | OpenAL playback; reports honestly when no device exists |
| Engine/Scripting | Lua 5.4 host and the script API bindings |
| Engine/Runtime | Play-mode driver: physics + scripts + audio over a Scene |
| Engine/Editor | ImGui editor: one file per panel, console, project manager, templates |
| Engine/App | `EditorMain`, `PlayerMain` entry points |

Data flow: the editor owns a `Scene`. Play takes a JSON snapshot, runs `Runtime::Update` each frame, and Stop restores the snapshot. Undo/redo uses the same snapshots, coalescing edits per interaction.
