# Development Status — 0.1.0

## Working

- Linux build and the editor.
- `StrataTests`: 30 tests, 0 failed.
- Scene view with lit meshes, shadows, sky, grid, picking and transform gizmos.
- Hierarchy, Inspector, Project Browser and console.
- Scene save/load, undo/redo, snapshots, and Play/Pause/Step/Stop.
- Lua object scripts and collision callbacks.
- Project templates: Empty, Basic 3D, First-Person Prototype, Third-Person Prototype, and Strata Test Chamber.
- Standalone project export, including `run.sh`/`run.bat`.
- Windows MinGW-w64 cross-compile. The editor and player link as PE32+ binaries.

## Not finished

- Windows runtime has not been run. MSVC, the native Windows file dialogs, and `run.bat` are also untested.
- No audio device was available here, so playback was not heard. The no-device path works.
- The Build menu, folder picker and Build & Run launch have not been clicked through in the UI. The export code and CLI were tested.
- Rotate and scale gizmos need more testing.
- Hierarchy drag-and-drop, Create Child, browser rename/delete and console tab completion have not been tried by hand.
- Display `:0` hits an X MIT-SHM `BadValue`; `:1` works. It appeared once on `:1`.
- Physics is a simple solver, not a production physics engine.
- Imports cover built-in meshes and OBJ. FBX, glTF, GLB, thumbnails and dependency tracking are not implemented.
- Brush/CSG editing and light baking are not implemented. Primitive world building works.
