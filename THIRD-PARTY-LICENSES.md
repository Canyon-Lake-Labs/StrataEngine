# Third-party licenses and notices

Strata Engine includes the following third-party components. Canyon Lake Labs
does not claim ownership of these components. Their original licenses and
copyright notices are preserved; full texts are in `third_party/licenses/`.

| Component | Version / source | License | Local notice |
|---|---|---|---|
| GLFW | 3.x, `third_party/glfw` | zlib/libpng | `third_party/licenses/GLFW-LICENSE.md` |
| Dear ImGui | 1.93.1 docking, `third_party/imgui` | MIT | `third_party/licenses/IMGUI-LICENSE.txt` |
| Lua | 5.4.7, `third_party/lua` | MIT | `third_party/licenses/LUA-COPYRIGHT.txt` |
| glad | generated OpenGL loader, `third_party/glad` | WTFPL or CC0-1.0, plus Apache-2.0 for generator output | `third_party/licenses/GLAD-LICENSE.txt`, `third_party/licenses/APACHE-2.0.txt` |
| stb_image / stb_image_write / stb_vorbis | `third_party/stb` | public domain or MIT | `third_party/licenses/STB-LICENSE.txt` |
| dr_wav / dr_mp3 | `third_party/dr_libs` | public domain or MIT-0 | `third_party/licenses/DR_LIBS-LICENSE.txt` |
| nlohmann/json | 3.12.0, single header | MIT | `third_party/licenses/NLOHMANN_JSON-LICENSE.txt` |
| OpenAL Soft | system runtime, dynamically loaded | LGPL-2.0-or-later | distribution's `libopenal` copyright; not vendored |
| MinGW-w64 runtime DLLs | `dist/windows` (GCC 14 cross-build) | GCC Runtime Library Exception / winpthreads terms | `third_party/licenses/MINGW-RUNTIME.txt` |

The project also uses the C++ standard library, OpenGL, X11 and the operating
system's window/audio drivers. Those are system components, not bundled Strata
code, and retain their own licenses.

Before a public binary release, run a fresh license audit against the exact
vendored commits and include the complete upstream license texts required by
the distribution. This file is a truthful inventory, not a substitute for the
upstream licenses.
