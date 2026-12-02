# Rendering (v0.3.7)

Strata uses a forward renderer: sky, shadow pass, lit opaque pass, grid, outline, debug lines, viewmodel, SSAO, then post (bright-pass, blur, composite). PBR-style shading is unchanged.

## Added in 0.3.7
- **Frustum culling.** Lit draws whose mesh bounds fall outside the camera frustum are skipped (`Viewport > Render Settings > Frustum Culling`). Meshes with no valid bounds are never culled, and wireframe mode draws everything.
- **Tone mapping selection.** ACES (default), Reinhard, Filmic and Linear clamp. The editor shows exposure in EV stops. The choice is saved in player settings (`toneMapper`).
- **`Renderer/RenderMath`.** Pure-logic helpers with unit tests: frustum tests, tone-map curves, EV conversion, fog factors (exp, exp2, linear, exponential height) and LOD selection with hysteresis.

## Status of the rest of the Priority 6 list
| Feature | Status |
|---|---|
| Point/spot/directional lights, shadow maps, PCF soft shadows | Existing |
| SSAO, bloom, FXAA, sharpen, exposure, ACES, distance fog | Existing |
| Frustum culling, tone-map choice, EV readout | New in 0.3.7 |
| Height/exp2 fog, LOD selection | Math and tests only; not yet wired into the shaders or meshes |
| Contact shadows, SSR, depth of field, volumetric fog, decals, water, terrain, occlusion culling | Not implemented |
| Global illumination | Not implemented (see below) |

## Global illumination investigation
The renderer has **no global illumination**. Its ambient term and SSAO are approximations: a hemisphere ambient colour plus screen-space darkening. They do not bounce light.

Options, in order of cost:
1. **Light probes.** Sample sparse SH L2 probes (9 coefficients per probe) and interpolate at objects. Cheapest and fits a forward renderer, but gives diffuse indirect only and needs baking.
2. **Irradiance volumes.** A regular 3D grid of probes with trilinear blending. Handles dynamic objects well, with light leaking near thin walls.
3. **Lightmaps.** The best static quality, but it needs unique UVs and an offline baker.
4. **Voxel GI.** Fully dynamic, but expensive and memory-heavy, and it needs compute-style passes the GL 3.3 / WebGL2 baseline lacks.

The likely next step is light probes. Any of these would be labelled as an approximation of GI, not full GI.

## Verification
Unit tests cover the math. The GL changes (culling in the lit loop, the post shader's tone-map switch) compile on native and web builds but were not visually checked on the build machine. Please check them in the editor on Windows or Linux.
