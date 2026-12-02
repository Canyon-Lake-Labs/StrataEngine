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

## Selection highlight

Selected objects get an orange fresnel rim in the lit shader. The older inverted-hull outline is off by default (Debug > Selection Outline) and is thinner when enabled; it is skipped for double-sided meshes because hulls look wrong without back-face culling. View > Render Settings > Sharpen adds a mild post sharpen (not true anti-aliasing). The rim is added before SSAO in post, so AO only darkens it in occluded creases.

## Viewport Tools

Tool controls live in a small floating "Viewport Tools" window at the top-right of the Scene Editor viewport: Select/Block/Entity, Carve, Move/Rotate/Scale, Local/Global, Grid, Snap (grid step and angle step), Show Colliders and a Help toggle for the on-screen controls hint. Drag its title bar to move it; close it with the X and reopen it from Window > Viewport Tools. It is not docked, and its position is not saved between launches. The main toolbar keeps Save/Undo/Redo/Play/Pause/Step and the view combo. Picking and camera navigation work normally anywhere the cursor is not over the window.

## Gizmos


- **Move** — arrows from the pivot; arrow length grows with object bounds.
- **Rotate** — three rings, one per axis (X red, Y green, Z blue; local or world per the toolbar), centred on the object pivot and sized from its bounds. Hover highlights a ring. Dragging follows the pointer's angular position around the ring plane, with continuous unwrapped rotation and an on-screen fallback when the camera is nearly edge-on; the first sample is taken at mouse-down so the object does not jump. Snap angle (1-90°) rounds the accumulated angle. The Inspector shows the result live; Undo/Redo works. Clicking away from a ring does not rotate.
- **Scale** — handles sit at the real face extents of the mesh/collider bounds (including off-center bounds), scaled by world scale. Each ±X/±Y/±Z handle resizes that side alone while the opposite face stays fixed. Hold **Alt** before or during the drag to scale uniformly on all three axes about the pivot; releasing Alt returns to per-face scaling from the same start state. With Snap on, the dragged axis extent snaps and the other axes follow by the same ratio.
- **Selection** — selected meshes get a smooth orange fresnel rim plus a faint tint. The optional inverted-hull outline is off by default to avoid wire-like edge artifacts. **View > Hide Tooltips** (also in Viewport Tools) hides the "Hold RMB…" viewport hint and editor hover tooltips.
- **Copy/Paste** — Ctrl+C snapshots the selected roots; Ctrl+V duplicates them with fresh UUIDs at the exact original transforms. Paste never relocates the original objects. Copy/Paste buttons are in Viewport Tools and Edit menu.
- **Grouping** — only folders are hierarchy drop targets. Dropping an object onto a regular mesh no longer reparents it and inherits the target's scale/rotation.
- **Unsaved work** — closing the window or choosing Exit with an unsaved scene/script shows **Save before leaving?** with Save and Exit, Discard and Exit, and Cancel.

## UI font

The UI uses the system Arial Bold Italic when installed (falling back to regular Arial, then the ImGui default). Toggle it with **View > Bold Italic UI Font** (editor) or the Hub About tab. The setting is not saved between launches; the default is on.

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

Play is `Ctrl+P` (Shift is no longer needed; `Ctrl+Shift+P` opens the command palette).

Tool shortcuts: `1` Move, `2` Rotate, `3` Scale, `B` Block, `Shift+E` Entity, `Shift+S` Select. Edit: Ctrl+C/Ctrl+V copy/paste as duplicates, Ctrl+D duplicate, Del delete.

## Rendering controls

**View > Quality** applies real presets (Very Low, Low, Medium, High, Ultra, Custom) that change shadow resolution, shadow softness, SSAO, bloom, FXAA, sharpen and fog. **View > Render Settings** exposes Shadows, Shadow Resolution (256-4096), Soft Shadows, Shadow Bias, Shadow Softness, Bloom, FXAA, Fog, SSAO (with a strength slider), Grid and Overlays. Directional and spot lights can cast shadows; point-light shadow maps are not implemented. SSAO is a screen-space approximation computed from the depth buffer (12 hemisphere samples per pixel, deterministic per-pixel rotation, no blur pass); it is not ray-traced. It only sees what is on screen, so occluders off-screen or hidden behind other geometry are missed, thin objects can halo, and the result is slightly grainy. It is skipped for the sky, wireframe mode and the first-person viewmodel. The radius is `RenderSettings::ssaoRadius` (default 0.6 world units); it has no UI control yet. The Scene menu controls shadows, sky, bloom, FXAA, fog, exposure and bloom strength. Scene Settings exposes ambient, sky, fog and environment intensity. Materials expose PBR metalness/roughness as well as the legacy specular values. SSAO is not global illumination; there is no GI/lightmap system yet.

## Input focus and look capture
- Gameplay input is active only while the Game View is hovered/focused and the window has focus. Otherwise Lua and weapons see no input; the Hammer camera and ImGui widgets are unaffected.
- In the Scene Editor, holding RMB that started over the Viewport captures the cursor for mouse-look. It releases on RMB up, leaving the viewport, changing tabs, Stop, or window focus loss. The Game View and StrataPlayer do not capture on RMB.
- In the first-person template, WASD moves relative to the view. The `CharacterController` turns the body to the view yaw and places the camera at eye height with the view's pitch and yaw. Arrow keys also turn the view.

## Weapons and viewmodels
- Weapon definitions live in project assets: `Assets/Weapons/*.strweapon` (JSON). A Weapon component's **Weapon Asset** field points at one; **Reload From Asset** reapplies it and **Save To Asset** writes it back. Scene values are only a cached fallback if the file is missing or invalid. The Asset Browser can create a weapon object or assign a weapon to the selection. Shared sources are in `Templates/Weapons`.

- Add a **Weapon** component through the Inspector or create a weapon from **GameObject > Weapons / Tools**.
- The weapon inspector exposes hitscan/projectile/physics-gun behavior, magazine, damage, spread, impulse, reload, recoil and a separate viewmodel transform/FOV.
- Viewmodels are rendered in Game View with a separate 54° (configurable) pass and a cleared depth buffer, the same idea as Source viewmodels.
- Weapons placed on the camera or its parent are player weapons. Number keys `1`–`9` select by weapon slot. The Test Chamber and First-Person template have a rifle on slot 1, a physics gun on slot 2 and an original procedural shotgun (`builtin:viewmodel_shotgun`, 8 pellets) on slot 3. The shotgun mesh is generated in code; no third-party assets are used.
- The physics gun grabs a dynamic body with LMB, holds it with a spring, throws/pushes with RMB, and tilts the held body with mouse movement.
- Rigidbodies have angular velocity (degrees/sec), angular drag and a rotation lock. Angular motion is integrated by the physics step, so props can pitch, roll and yaw.
- **Modular Fire Animation** in a Weapon component replaces the built-in recoil path: add named parts such as `animation1`, `animation2`, set additive offsets/rotation/scale, duration and `Near`, then choose speed and return behavior. **Prebuilt Raise** is the simple no-stage option that raises the viewmodel from below the player back to its aim spot.

## Hierarchy folders

**+ New / GameObject > New Folder** creates an empty organizational object (serialized `isFolder` flag) that is selected and ready to rename. Folders are shown distinctly in the Hierarchy. Drag objects in and out with the normal reparenting (world position is kept). Undo, delete and duplicate treat a folder like any object. A folder still has a transform, so moving it moves its children.

## Workspaces, preferences and panels

- **Window > Workspace** (or the toolbar combo) switches between ten presets: General, Level Design, Scripting, Animation, Materials, Lighting, UI Design, Physics, Debugging, Multiplayer. Save your own layout under a name; **Reset Layout** restores the active preset. The layout and active workspace persist between sessions.
- **Window > Preferences** holds theme (dark, light, industrial), accent color, UI scale, snapping, tooltips and panel visibility, saved automatically.
- **Help > Keyboard Shortcuts** lists every shortcut with a search box.
- Warnings and errors appear as toast notifications; the history is in **Window > Notifications**.
- Bottom panels, all dockable: Project Browser, Console, Output (filterable log), Profiler (CPU time per phase: runtime, viewport, panels, render) and Build Log (output of Export Standalone, Compile Game and Build & Run).

## Command palette

`Ctrl+Shift+P` (or **View > Command Palette...**) opens a searchable list of console commands and menu actions (Save Scene, Undo, Play, Build, window toggles, Reset Layout). Type to filter, Up/Down + Enter or click to run, Escape closes. Commands that need arguments open the console with the name pre-typed and a hint instead of running.

## Prefabs

Select an object and use **GameObject > Create Prefab from Selection** (edit mode, project required). The subtree is saved to `Assets/Prefabs/<Name>.strprefab` (JSON: `format`, `version`, `name`, `objects`); existing files are never overwritten (`_2`, `_3` suffixes). Instantiate by double-clicking a prefab in the Project Browser, its context menu, or the Hierarchy context menu. Instances get new UUIDs; hierarchy and components are preserved.

Limitations: a prefab is a plain copy. There is no link to the file, no overrides and no propagation of later edits. The root is stored at its world position (rotation/scale stay local). References between objects (by id) are not remapped outside the prefab.

## Chapters

Set chapter number/title/start and the next scene in **Scene → Chapter Settings**. Add chapter entries to a Game Menu component. An Entity I/O trigger can send `EndChapter` or `LoadScene`; the runtime loads the configured next scene and starts it in the editor or player.

## Game menu

The **Material & Shader Editor** (View menu) edits `.strmat` materials and GLSL shaders; see `docs/materials.md`.

The **Animation** window (View menu) edits clips, events, blend spaces and state machines; see `docs/animation.md`.

Create **GameObject > Game Menu**. The component can use the **Strata Default Menu** (Resume/Quit) or turn that off and build buttons in the Inspector. Each button has a label, action (`resume`, `quit`, `restart`, `load_scene`, `run_script`) and argument. The same menu renders in the editor Game View and in the standalone `StrataPlayer`. A menu script path can be opened in the Script Editor for custom action code.

## Script editor

Open a script by double-clicking it in the Project Browser or using **Edit Script** in the Inspector. **Assets > New GDScript...** and **New Lua Script...** create a starter file. The script editor can save, reload, and check the GDScript-to-Lua translation.

Features (0.3.5):

- Tabs for several scripts, line numbers, Lua syntax highlighting (engine API names get their own colour), and find / replace with case and whole-word options.
- Autocomplete (Ctrl+Space, and as you type) for keywords, snippets, words already in the file, and the engine API: `Input.`, `Scene.`, `Events.` and so on, plus `obj:` methods. Snippets and script templates are built in.
- Error and warning highlighting: syntax errors come from the Lua compiler, warnings from a lint pass (unbalanced blocks, accidental globals). A Problems list jumps to the line.
- Go to definition, find references, and Format Document (re-indents by block depth).
- Breakpoints (click the gutter), a watch list, and a Debug panel showing locals at the stop.
- Fold markers jump between a block's start and end. They are navigation only: the text is not collapsed, because the ImGui text widget cannot hide lines.

**Debugger behaviour.** Lua cannot be blocked from inside its line hook, so a breakpoint hit is recorded and the editor pauses play at the end of that frame. Locals and watches show the values captured at the hit. Breakpoints use 1-based line numbers.

**Hot reload.** Saving a script while the game is playing or paused reloads it in every object that uses it. The new code runs in the object's live environment: functions are replaced, and variables that already hold data keep their current values. Local variables captured by a replaced function start over. If the new file has a syntax error, the old code keeps running and the error is shown. Nothing reloads in Edit mode.

## Components

**Add Component** opens a searchable list. Typing matches the name or an alias ("sound" finds Audio Source, "sun" finds Light). Hover an entry for a description; a greyed entry says why it cannot be added. **Presets** adds a ready-made set (for example Physics Prop = Mesh Renderer + Box Collider + Rigidbody) and skips components the object already has.

Right-click a component header for Copy Component, Paste Values (same type only), Reset (back to defaults, keeping Enabled) and Remove. **Add Component > Paste Component** adds the copied component to the selected object. Warnings and errors (no collider on a Rigidbody, a Script with no file, a Joint without a Rigidbody) appear at the top of the component. Editing is disabled during play.

## Console

Toggle with `~`. The console floats by default; drag it by the title bar, resize it from any edge, or dock it into the bottom panel. Ctrl+Shift+P opens the command palette. Scene Editor camera look captures the cursor only while RMB is held over the Viewport; releasing RMB restores it. Gameplay input is live only while the running Game View is hovered and focused, so editing panels do not fire the gun or move the player. Viewport Tools is brought above viewport content and clamped inside the viewport; the Scene/Game tabs stay pinned at the top of the viewport. Commands: help, clear, version, quit, status, scene_list, scene_load, scene_save, object_list, object_create, object_delete, show_fps, r_wireframe, r_vsync, editor_reload. Tab completes, Up/Down recalls history.

## Launch flags

`--play`, `--frames N`, `--screenshot <png>`, `--game-view`, `--view top|front|right`, `--slot N`, `--script <path>`, `--check-updates`, `--no-shadows`, `--no-bloom`, `--no-fxaa`, `--no-viewmodel`, and `--export-templates <dir>`.

## Templates

Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, Strata Test Chamber, and GDScript Starter.

## Source/Hammer parity status

Implemented: free-fly camera, grid snapping, Block/Entity tools, entity palette, scene/game tabs, PBR/HDR rendering, shadow maps, viewmodels, configurable weapons, physics gun, script editor.

Not yet implemented: true BSP/CSG compilation, displacements, VisGroups, entity I/O graphs, FGD entity schemas, 2D viewport grid editing, model/material asset editors, lightmap baking, physics constraints, and a full Source-compatible entity system. This is a Source-inspired foundation, not a 1:1 Hammer clone.

View > Render Settings also has Tone Mapping (ACES, Reinhard, Filmic, Linear), an EV readout beside Exposure, and Frustum Culling. See docs/rendering.md.
