# Roadmap

## 0.3.0

- Real ring-drag rotation gizmo with snapping and undo/redo; spot-light shadow maps, soft PCF, configurable shadow resolution and real render-quality presets; standalone splash and main menu, save/load/pause/settings/credits in StrataPlayer; player pointer capture and legacy-menu suppression.

## 0.2.0

- Hub, native updater, chapters, first-person player camera, mesh colliders, Source-style menus and 0.2.0 packaging.

## 0.1.0

Renderer, scenes, assets, physics, Lua, audio, docking editor, Play/Pause/Stop, console, project manager, templates, tests, and standalone export.

## Next

- Practical indirect lighting: irradiance volumes/light probes plus static lightmap baking, with an explicit fallback when unavailable. No GI is claimed in 0.3.0.
- Point-light shadow maps and HDR environment-map assets/reflections.
- Build the SDK described in [SDK.md](SDK.md): stable scripting API, importers, runtime export, C++/Lua modding, docs, and SDK terms for modding and source access.
- Finish Windows packaging and test the Windows runtime.
- Native Windows file dialogs.
- More gizmo testing and snapping edge cases.
- Done since 0.3.0: Lua timers/HUD/save variables, interaction (use key).
- Prefabs, animation, skeletal meshes, PBR materials.
- Script hot reload and a script debugger.
- UI tests and a CI build matrix.
- FBX/glTF/GLB importers, thumbnails, and reimport settings.
- Brush/CSG editing.
