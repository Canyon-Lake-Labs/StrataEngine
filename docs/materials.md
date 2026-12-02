# Materials and shaders

Open **View → Material & Shader Editor**.

## Material tab
- Albedo, metallic, roughness, emission, opacity, AO strength, normal strength, height scale, UV scale/offset.
- Texture slots: albedo, normal, roughness, metallic, emission, AO, height, opacity.
- 12 presets, and variants (a variant stores only the values it overrides).
- Live preview: a CPU-rendered lit sphere, not the engine renderer.
- **Apply to Selected Object** writes to the selection's MeshRenderer. **Save/Load .strmat** use project-relative paths.

**Limitation:** the lit shader samples albedo, emission, metallic, roughness and UV scale only. The normal, AO, height and opacity maps and their strengths are saved but not rendered yet.

## Shader tab
- Fragment shader editing, syntax-highlighted read-only view, templates, lint, driver compile errors with line numbers.
- Uniform sliders for `uniform float/int` (optional `// range lo hi` comment). `uTime` and `uResolution` are supplied.
- Live GL preview on a fullscreen triangle.

**Not implemented:** visual node editing.
