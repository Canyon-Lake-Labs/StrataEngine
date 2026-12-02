# Runtime
`Runtime::Update` advances physics at a fixed step (default 1/60 s), runs script `update`, dispatches collision callbacks, and flushes deferred destroys. `StrataPlayer` uses the same Runtime without the editor: it renders the scene's primary camera, or a fallback camera if none exists. Esc opens the pause overlay; F5 quicksaves.

## Rendering notes

Direct lighting uses PBR/GGX with inverse-square light attenuation and softened spot-cone falloff. Directional and spot lights can cast shadow maps; shadow resolution, bias and soft PCF are configurable. SSAO is a screen-space approximation. There is no global-illumination or lightmap-baking system yet; do not interpret SSAO as GI.

MeshRenderer `doubleSided` (default false) disables backface culling for that object's lit and shadow draws; the lit shader already flips the normal on back faces. Collision is unaffected. The selection rim is editor-only: the player and viewmodel pass render with `uSelection=0`.

## Physics
Strata's solver is an original C++20, Box3D-inspired rigid-body simulation. It uses oriented boxes and spheres, SAT box manifolds with up to four contact points, sequential normal and two-axis friction impulses, restitution, warm starting, quaternion integration and per-island sleeping. Dynamic bodies use box/sphere inertia tensors; static bodies participate in contacts. Static mesh colliders use a triangle BVH, dynamic ones a convex hull. Joints (ball, hinge with optional angle limits, fixed) and a swept test for fast bodies are included.

Limits: this is not a full Box3D port. It has no motors, vehicle/tire model, cloth, height-field contacts, multithreading, SIMD or large-world coordinates. Flat four-point face manifolds are reduced to a support centroid to keep stacks stable; edge/overhang contacts retain torque so boxes tip naturally. `lockRotation` keeps characters upright. The floor is a static plane contact.

## Character controller
`CharacterController` is a kinematic capsule (origin at the feet) moved by `CharacterMotor` with collide-and-slide in fixed substeps of at most 1/120 s, so movement is frame-rate independent. It handles walking, sprinting, crouch speed, acceleration/friction, air control, slope limits, step-up onto stairs, ground snapping on the way down, coyote time, jump buffering, variable jump height, optional air jumps and a fall reset back to the spawn point. Modes: First Person, Third Person (collision-aware boom), Top Down, Free Fly, Spectator (no collision) and Custom (motor runs, camera is left to scripts). The controller ignores its own child colliders, and weapon/use raycasts skip the shooter's body.

Every tuning value is editable in the Inspector. Input: WASD move, mouse or arrow keys look, Space jump, Shift sprint, Ctrl crouch, and E/Q (or Space/Ctrl) rise/fall in the fly modes. Gameplay input is blocked while the Game View is not hovered or the window is unfocused, so clicking editor UI cannot fire or move the player.

The first-person and third-person templates use this controller; the Player object holds the controller and a child body mesh, and the controller drives "Main Camera".

### Debug view
The debug view draws the following in the world:

- the capsule (green on the ground, yellow in the air)
- the last ground probe (cyan when it hit)
- contact points with their normals
- the ground normal (blue)
- the input direction (white)
- the velocity (orange, 0.25 m per m/s)

A text readout in the top-left shows:

- speed, plus horizontal and vertical velocity, and the measured speed
- grounded state and the object underneath
- ground normal and slope angle
- wall/ceiling/step/snap flags and the contact count
- held inputs and look angles
- frame time and physics substep time

Ways to turn it on:

- **Show Debug** on the component in the Inspector (saved with the scene)
- **Debug > Controller Debug (all)** in the editor, for every controller
- `cl_showcontroller [0|1]` in the StrataPlayer console, for every controller

It draws only during play.

## Console
In StrataPlayer, `` ` `` opens the console. `help` lists every command.

- **Always available:** `getpos`, `restart`, `cl_showfps`, `cl_showcontroller`, `echo`, `clear`, `quit`.
- **Need `sv_cheats 1`:** `noclip`, `noclip_speed`, `god`, `notarget`, `timescale`, `gravity`, `setpos <x> <y> <z>`, `ent_list`, `ent_find`, `map <scene>`.

`setpos` teleports the player's controller and clears its velocity and ground state. `god` and `notarget` set the script variables `cheat_god` and `cheat_notarget` for game scripts to read.

## Weapons
Weapon stats are loaded from `.strweapon` project assets at scene start (`Assets/Weapons/`), and the templates create those files. The component keeps cached values as a fallback for old scenes or missing assets; the procedural viewmodel meshes remain as a fallback visual.

The first-person and test-chamber templates include a rifle (slot 1), physics gun (slot 2) and an original procedural shotgun (slot 3, 8 pellets, built-in mesh `builtin:viewmodel_shotgun`). Pellet and spread values are editable on the Weapon component.

## Player presentation
`StrataPlayer <project>` runs a splash and a main menu before the game; a bare `.strscene` goes straight into the game. Pass `--no-splash` / `--no-menu` to skip them. With `menu.startWithMenu=false` the player starts directly in the start scene. The editor never shows either. In standalone play the shell owns menus; a scene's legacy `Game Menu` component no longer auto-opens over it.

Configure it with an optional `presentation` object in the project file (all fields optional; missing or invalid values fall back to defaults, unknown or duplicate menu entry ids are dropped):

```json
"presentation": {
  "splash": {"enabled": true, "fadeIn": 0.8, "hold": 1.6, "fadeOut": 0.8, "skippable": true,
             "engineName": "STRATA ENGINE",
             "copyright": "Copyright (c) {year} Canyon Lake Labs", "year": "2026"},
  "menu": {"startWithMenu": true, "backgroundScene": "Assets/Scenes/menu.strscene", "backgroundCamera": "MenuCamera",
           "title": "My Game", "subtitle": "", "accentColor": "#E8742A", "backgroundColor": "#080A0F",
           "music": "Assets/Audio/menu.ogg", "musicVolume": 0.6,
           "entries": [{"id": "continue"}, {"id": "new_game", "label": "Play"}, {"id": "quit"}],
           "chapters": [{"label": "Chapter 1", "scene": "Assets/Scenes/ch1.strscene"}],
           "credits": [{"heading": "Team", "lines": ["Name"]}]}
}
```

Entry ids: `continue`, `new_game`, `load_game`, `chapters`, `settings`, `credits`, `quit`. Continue is hidden when there are no valid saves, Chapters when none are configured. There is no add-ons entry. The background is rendered by the normal SceneRenderer with a slow camera sway. Music uses a real `AudioSource` and plays only if an audio device exists.

### Saves
`Saves/*.strsave` is JSON (`format: strsave`, `version: 1`) holding the scene document plus the Player and primary-camera pose. Continue loads the newest valid save; unreadable saves show in Load Game with their error. Not captured: Lua/script variables, physics internals, audio playback, pending entity I/O. Writes go to a temp file then rename.

### Settings
Quality preset (Very Low through Ultra), shadows, shadow resolution, soft shadows, bloom, FXAA, SSAO, fog, fullscreen, VSync, window size, master volume (when audio is available) and mouse sensitivity, stored at `<user data>/Players/<project>/settings.json`.
