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
| Engine/Physics | Fixed-step bodies, colliders, mesh collision (BVH/convex hulls), joints, raycasts, collision events; `CharacterMotor` (kinematic capsule mover used by `CharacterController`) |
| Engine/Audio | OpenAL playback, reports when no device is present |
| Engine/Scripting | Lua host and object/input/scene bindings |
| Engine/Runtime | Play mode physics/scripts/audio/characters/weapons, `GameConsole` (player console and cheats), `ControllerDebug` (controller gizmos and readout shared by editor and player), plus PlayerShell presentation (splash, menu, pause, saves, settings) and save-game serialization |
| Engine/Editor | ImGui panels, console, project manager, templates |
| Engine/App | `EditorMain` and `PlayerMain` |
| Tools/TeamCreate | Node.js Team Create server (`server.mjs`, loopback HTTP + bearer token, run behind a tunnel) and sync client (`sync.mjs`) |

Each frame `Runtime::Update` reads input into every `CharacterController`, advances the motor in fixed substeps, and then places the controller's camera. Rigid bodies step separately in `PhysicsWorld`. The motor queries the same colliders through capsule sweeps, so the character pushes against the world but is not a rigid body.

The editor owns a `Scene`. Play mode stores a JSON snapshot, runs `Runtime::Update`, and Stop restores the snapshot. Undo/redo uses the same snapshots. `StrataPlayer` in a project runs a separate `PlayerShell` presentation layer; the editor never loads the splash or startup menu. The scene format remains backward compatible, and the optional project `presentation` block defaults when absent.
