# Editor
Layout: toolbar (Save/Undo/Redo, Play/Pause/Step, Move/Rotate/Scale, Global/Local, Grid, Snap, camera mode), Hierarchy (left), Viewport (centre), Inspector (right), Project Browser (bottom), and the console.

- Viewport: click to pick, gizmo to transform, orbit/pan/zoom with the mouse.
- Console: toggle with `~`. Commands: help, clear, version, quit, status, scene_list, scene_load, scene_save, object_list, object_create, object_delete, show_fps, r_wireframe, r_vsync, editor_reload. Tab completes, Up/Down recalls history.
- Play/Pause/Stop: Play snapshots the scene; Stop restores it.
- Themes: Dark, Light, Industrial (Window menu).
- Start screen: recent projects, open by path, create from template.
- Flags: `--play`, `--frames N`, `--screenshot <png>`, `--export-templates <dir>`.

## Templates

The project manager exposes Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, and Strata Test Chamber. Each is a real scene with editable objects and original scripts; the first-person and third-person templates use the Lua controller examples in `Assets/Scripts/`.
