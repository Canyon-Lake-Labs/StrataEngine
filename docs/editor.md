# Editor

The editor uses a Unity-style layout: toolbar, Hierarchy on the left, Scene/Game viewport in the centre, Inspector on the right, Project Browser along the bottom, and a console.

## Scene Editor and Game View

The viewport has two tabs:

- **Scene Editor** — free-fly editor camera, selection, gizmos, colliders, lights and Block/Entity tools.
- **Game View** — the camera in the scene, first-person viewmodel, weapon HUD and crosshair.

Press **Play** and the viewport switches to Game View automatically. Press **Stop** and it returns to Scene Editor. You can click either tab at any time.

## Scene camera

The Scene camera is a Hammer-style free-fly camera, not an orbit camera.

| Input | Action |
| --- | --- |
| Right mouse drag | Look |
| W / A / S / D | Fly forward / left / back / right |
| Q or C | Move down |
| E or Space | Move up |
| Shift | Boost speed |
| Ctrl | Slow speed |
| Mouse wheel | Change fly speed |
| F | Focus the selected object |

Top, Front and Right orthographic views are available in the viewport toolbar. The camera still moves with WASD in those views.

## Tools

- **Select** — click objects, use the move/rotate/scale gizmos.
- **Block** — drag on the ground to create a block. Snap uses the toolbar grid size. Esc-style cancellation is not wired yet; release the mouse to finish.
- **Entity** — choose an item in the palette and click a surface. The palette includes the rifle, physics gun, lights, camera, cube and sphere.
- **Carve** — select a cutter and one or more target objects, then use the toolbar Carve button or Tools > Carve Selection. This is axis-aligned box subtraction.
- **Entity I/O Trigger** — creates a trigger volume with an Entity I/O component. Outputs fire on OnStartTouch/OnTrigger and support Enable, Disable, Kill, TurnOn, TurnOff, SetPosition, SetVelocity, AddVelocity and SetAngularVelocity.
- **Import VMF** — File > Import VMF imports world brushes as axis-aligned blocks, point lights, player starts and props from a Valve Map Format file.
- **VisGroups** — edit comma-separated visgroups in the Inspector and toggle them from the VisGroups menu. Hidden groups are skipped by editor rendering and picking.
- 2D Top/Front/Right views draw construction grids; Block and Entity placement use the active orthographic plane.
- **Displacement / Terrain** creates a subdivided height-field surface with editable resolution, size and height scale.
- **MeshCollider** uses a referenced mesh's bounds/raycast for collision and picking; BoxCollider remains the fast primitive option.
- Move handles draw as arrows. Scale handles are six separate +X/-X/+Y/-Y/+Z/-Z squares so one face can extend while the opposite face stays fixed.
- **Import FGD** loads entity class declarations and opens the FGD Entity Classes panel.
- **Help → Check for Updates…** checks the public GitHub release endpoint and opens the release page.
- **StrataHub** is the separate project launcher with Add, Remove, Delete, Create and Open actions.

Tool shortcuts: `1` Move, `2` Rotate, `3` Scale, `B` Block, `Shift+E` Entity, `Shift+S` Select.

## Rendering controls

The Scene menu controls shadows, sky, bloom, FXAA, fog, exposure and bloom strength. Scene Settings exposes ambient, sky, fog and environment intensity. Materials expose PBR metalness/roughness as well as the legacy specular values.

## Weapons and viewmodels

- Add a **Weapon** component through the Inspector or create a weapon from **GameObject > Weapons / Tools**.
- The weapon inspector exposes hitscan/projectile/physics-gun behavior, magazine, damage, spread, impulse, reload, recoil and a separate viewmodel transform/FOV.
- Viewmodels are rendered in Game View with a separate 54° (configurable) pass and a cleared depth buffer, the same idea as Source viewmodels.
- Weapons placed on the camera or its parent are player weapons. Number keys `1`–`9` select by weapon slot. The Test Chamber has a rifle on slot 1 and a physics gun on slot 2.
- The physics gun grabs a dynamic body with LMB, holds it with a spring, throws/pushes with RMB, and tilts the held body with mouse movement.
- Rigidbodies have angular velocity (degrees/sec), angular drag and a rotation lock. Angular motion is integrated by the physics step, so props can pitch, roll and yaw.
- **Modular Fire Animation** in a Weapon component replaces the built-in recoil path: add named parts such as `animation1`, `animation2`, set additive offsets/rotation/scale, duration and `Near`, then choose speed and return behavior. **Prebuilt Raise** is the simple no-stage option that raises the viewmodel from below the player back to its aim spot.

## Chapters

Set chapter number/title/start and the next scene in **Scene → Chapter Settings**. Add chapter entries to a Game Menu component. An Entity I/O trigger can send `EndChapter` or `LoadScene`; the runtime loads the configured next scene and starts it in the editor or player.

## Game menu

Create **GameObject > Game Menu**. The component can use the **Strata Default Menu** (Resume/Quit) or turn that off and build buttons in the Inspector. Each button has a label, action (`resume`, `quit`, `restart`, `load_scene`, `run_script`) and argument. The same menu renders in the editor Game View and in the standalone `StrataPlayer`. A menu script path can be opened in the Script Editor for custom action code.

## Script editor

Open a script by double-clicking it in the Project Browser or using **Edit Script** in the Inspector. **Assets > New GDScript...** and **New Lua Script...** create a starter file. The script editor can save, reload, and check the GDScript-to-Lua translation.

## Console

Toggle with `~`. Commands: help, clear, version, quit, status, scene_list, scene_load, scene_save, object_list, object_create, object_delete, show_fps, r_wireframe, r_vsync, editor_reload. Tab completes, Up/Down recalls history.

## Launch flags

`--play`, `--frames N`, `--screenshot <png>`, `--game-view`, `--view top|front|right`, `--slot N`, `--script <path>`, `--check-updates`, `--no-shadows`, `--no-bloom`, `--no-fxaa`, `--no-viewmodel`, and `--export-templates <dir>`.

## Templates

Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, Strata Test Chamber, and GDScript Starter.

## Source/Hammer parity status

Implemented: free-fly camera, grid snapping, Block/Entity tools, entity palette, scene/game tabs, PBR/HDR rendering, shadow maps, viewmodels, configurable weapons, physics gun, script editor.

Not yet implemented: true BSP/CSG compilation, displacements, VisGroups, entity I/O graphs, FGD entity schemas, 2D viewport grid editing, model/material asset editors, lightmap baking, physics constraints, and a full Source-compatible entity system. This is a Source-inspired foundation, not a 1:1 Hammer clone.
