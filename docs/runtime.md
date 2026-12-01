# Runtime
`Runtime::Update` advances physics at a fixed step (default 1/60 s), runs script `update`, dispatches collision callbacks, and flushes deferred destroys. `StrataPlayer` uses the same Runtime without the editor: it renders the scene's primary camera, or a fallback camera if none exists. Esc quits.

## Rendering notes

MeshRenderer `doubleSided` (default false) disables backface culling for that object's lit and shadow draws; the lit shader already flips the normal on back faces. Collision is unaffected. The selection rim is editor-only: the player and viewmodel pass render with `uSelection=0`.

## Physics
Strata's solver is an original C++20, Box3D-inspired rigid-body simulation. It uses oriented boxes and spheres, SAT box manifolds with up to four contact points, sequential normal and two-axis friction impulses, restitution, warm starting, quaternion integration and per-island sleeping. Dynamic bodies use box/sphere inertia tensors; static bodies participate in contacts. Mesh colliders use mesh bounds for simulation and mesh triangles for raycasts.

Limits: this is not a full Box3D port. It has no continuous collision detection, joints, motors, vehicle/tire model, cloth, height-field contacts, multithreading, SIMD, large-world coordinates or full convex-hull support. Flat four-point face manifolds are reduced to a support centroid to keep stacks stable; edge/overhang contacts retain torque so boxes tip naturally. `lockRotation` keeps characters upright. The floor is a static plane contact.

## First-person template
The generated player Rigidbody sets `lockRotation`; `fps_controller.lua` derives the body yaw from the camera's world forward and moves W/S/A/D in that view basis (W is always view-forward), while `fps_camera.lua` applies local pitch only. Gameplay input is blocked while the Game View is not hovered or the window is unfocused, so clicking the editor UI cannot fire or move the player.

## Weapons
Weapon stats are loaded from `.strweapon` project assets at scene start (`Assets/Weapons/`), and the templates create those files. The component keeps cached values as a fallback for old scenes or missing assets; the procedural viewmodel meshes remain as a fallback visual.

The first-person and test-chamber templates include a rifle (slot 1), physics gun (slot 2) and an original procedural shotgun (slot 3, 8 pellets, built-in mesh `builtin:viewmodel_shotgun`). Pellet and spread values are editable on the Weapon component.
