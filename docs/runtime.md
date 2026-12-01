# Runtime
`Runtime::Update` advances physics at a fixed step (default 1/60 s), runs script `update`, dispatches collision callbacks, and flushes deferred destroys. `StrataPlayer` uses the same Runtime without the editor: it renders the scene's primary camera, or a fallback camera if none exists. Esc quits.

## Rendering notes

MeshRenderer `doubleSided` (default false) disables backface culling for that object's lit and shadow draws; the lit shader already flips the normal on back faces. Collision is unaffected. The selection rim is editor-only: the player and viewmodel pass render with `uSelection=0`.

## Physics limits
The solver works on world-axis-aligned boxes and spheres (AABBs). It is not a full convex rigid-body solver: there are no oriented contacts, inertia tensors or torques. One targeted exception exists: a dynamic box (not `lockRotation`) resting on a static box with its center of mass past, or within 5% of its half extent of, the support edge pivots about that edge, gets a small horizontal bias and slides off. Boxes supported by anything else (stacks, floor, a second platform under the center) are not tipped. Tilt is visual (euler angles); the collider remains the AABB of the rotated box. Rigidbodies with `lockRotation` (characters) never tip.

## First-person template
The generated player Rigidbody sets `lockRotation`; `fps_controller.lua` yaws the body only and forces x/z rotation to 0 each frame (so older scenes also stay upright), while `fps_camera.lua` applies local pitch only.

## Weapons
Weapon stats are loaded from `.strweapon` project assets at scene start (`Assets/Weapons/`); the component keeps cached values as a fallback and the procedural viewmodel meshes remain.

The first-person and test-chamber templates include a rifle (slot 1), physics gun (slot 2) and an original procedural shotgun (slot 3, 8 pellets, built-in mesh `builtin:viewmodel_shotgun`). Pellet and spread values are editable on the Weapon component.
