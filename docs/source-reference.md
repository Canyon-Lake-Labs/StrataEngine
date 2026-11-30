# Source/Hammer research notes

This file records the public references used while building the Source-inspired editor layer. No Valve code, VMF/BSP data, Brush geometry, or proprietary assets are copied into Strata.

## References

- Valve Developer Community, [Source](https://developer.valvesoftware.com/wiki/Source)
- Valve Developer Community, [Source 2](https://developer.valvesoftware.com/wiki/Source_2)
- Valve Developer Community, [Valve Hammer Editor](https://developer.valvesoftware.com/wiki/Valve_Hammer_Editor)
- Valve Developer Community, [Valve Hammer Editor (Source 2)](https://developer.valvesoftware.com/wiki/Valve_Hammer_Editor_(Source_2))
- Valve Developer Community, [Hammer Overview](https://developer.valvesoftware.com/wiki/Source_2/Docs/Level_Design/Hammer_Overview)
- Valve Developer Community, [Navigation](https://developer.valvesoftware.com/wiki/Source_2/Docs/Level_Design/Navigation)
- Valve Developer Community, [Entity](https://developer.valvesoftware.com/wiki/Entity)
- Valve Developer Community, [Inputs and Outputs](https://developer.valvesoftware.com/wiki/Inputs_and_Outputs)
- Valve Developer Community, [Brush](https://developer.valvesoftware.com/wiki/Brush)
- Valve Developer Community, [Displacement](https://developer.valvesoftware.com/wiki/Displacement)
- Valve Developer Community, [Viewmodel](https://developer.valvesoftware.com/wiki/Viewmodel)
- Valve Developer Community, [Weapon script](https://developer.valvesoftware.com/wiki/Weapon_script)
- Valve Developer Community, [Weapon physgun](https://developer.valvesoftware.com/wiki/Weapon_physgun)
- Valve Developer Community, [Physically Based Rendering](https://developer.valvesoftware.com/wiki/Physically_Based_Rendering)
- Unity Documentation, [Unity Engine manual](https://docs.unity.com/en-us/engine/current/manual)
- Unity Documentation, [Scene view reference](https://docs.unity3d.com/Manual/UsingTheSceneView.html)
- Unity Documentation, [Game view reference](https://docs.unity3d.com/Manual/GameView.html)

The live Valve wiki uses Anubis bot protection. Archived snapshots were used for reading; links above are the canonical public pages.

## Implemented from the reference set

- Right-mouse + WASD free-fly camera, with Q/E/C/Space vertical movement and Shift boost.
- Select, Block and Entity tools with grid snapping and a surface-aware entity placement.
- Scene Editor / Game View tabs, with Play switching to Game View and Stop restoring Scene Editor.
- PBR-style metalness/roughness, HDR rendering, ACES tonemapping, bloom, FXAA, fog and sun/sky shading.
- Directional shadow map with PCF filtering and selectable shadow-casting light.
- Separate first-person viewmodel pass with configurable 54° FOV and transform.
- Configurable hitscan, projectile, melee and physics-gun behavior, ammo/reload and weapon slots.
- Physics-gun grab/hold/throw using the existing rigid-body world.
- Lua and a Godot-style GDScript subset with callback translation and an in-editor script editor.

## Deliberately not claimed

- 1:1 Hammer compatibility.
- BSP/VMF loading or compilation, CSG carve, displacements, sewing/painting, VisGroups, FGD schemas.
- Source-compatible entity I/O graphs and input/output execution.
- 2D orthographic grid editing, model/material asset editors, lightmap baking, VRAD, or Source 2 mesh tools.
- Full GDScript compatibility (signals, await, match, typed collections, Vector2/Vector3).

The next honest step is not to call this a clone; it is to keep expanding the editor tool model and add a real document/undo model for brushes, entities and I/O.
