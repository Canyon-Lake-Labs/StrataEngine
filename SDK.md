# Strata SDK (planned)

Status: **roadmap only. Nothing here is implemented yet.** Today the engine offers templates, Lua scripting, and standalone export (see [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md)); the SDK would package and formalize these.

## Planned scope
- **Project templates:** versioned, documented starting projects (extending the current Empty / Basic 3D / prototypes / Test Chamber).
- **Scripting API:** a stable, versioned Lua API with reference docs and compatibility rules.
- **Asset importers:** documented importer interfaces (glTF/GLB/FBX, textures, audio) and reimport settings.
- **Runtime export:** supported, reproducible standalone builds per platform, built on the existing export path.
- **C++/Lua modding:** a defined extension surface for C++ modules and Lua mods, with a stable-ABI/versioning policy to be decided.
- **Docs:** getting-started, API reference, and sample projects.
- **Licensing:** SDK terms and distribution rules, written with the engine license ([LICENSE](LICENSE)).

## License requirement
The engine's current license does not by itself grant rights to publicly distribute games built with it. **A separate game-runtime/output license must be defined and published before the SDK or exported runtimes are used for public game distribution.** The SDK should not be released as ready for distribution until that license exists.
