// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include "Renderer/Camera.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/Material.h"
#include "Renderer/Shader.h"
#include <vector>

namespace strata {

class Scene;
class GameObject;

struct RenderSettings {
    bool wireframe = false;
    bool shadows = true;
    bool grid = true;
    bool outline = false;     // optional inverted-hull selection outline (off by default; the lit shader draws a rim instead)
    bool sky = true;
    bool overlays = false;    // editor gizmos (colliders, lights, cameras); Viewport Tools toggle
    bool bloom = true;
    bool fxaa = true;
    bool sharpen = false;     // optional clamped unsharp mask in post (4-tap)
    bool fog = true;
    bool ssao = true;         // screen-space ambient occlusion (not ray-traced)
    int shadowResolution = 2048; // 256..4096; actually recreates the shadow target
    bool softShadows = true;     // wider PCF kernel
    float shadowBias = 0.0012f;
    float shadowSoftness = 1.0f; // 0 = hard-ish, 1 = wider PCF
    float exposure = 0.95f;
    float bloomStrength = 0.30f;
    float ssaoRadius = 0.6f;    // view-space sample radius, world units
    float ssaoStrength = 1.0f;  // 0 = no darkening, 1 = full AO
    int toneMapper = 0;         // ToneMapper: 0 ACES, 1 Reinhard, 2 Filmic, 3 Linear
    bool frustumCulling = true; // skip lit draws whose bounds are outside the camera frustum
};

enum class RenderQuality { VeryLow, Low, Medium, High, Ultra, Custom };
void ApplyRenderQuality(RenderSettings& rs, RenderQuality q);

struct ViewModelDraw {
    class Mesh* mesh = nullptr;
    Mat4 model = Mat4::Identity();
    Material material;
    float fov = 54.0f;
    bool active = false;
};

struct PickHit {
    GameObject* object = nullptr;
    float distance = 0.0f;
};

// Forward renderer: sky -> shadow pass -> lit opaque pass -> grid -> outline -> debug lines.
class SceneRenderer {
public:
    ~SceneRenderer();
    bool Initialize();      // requires a current GL context
    void Shutdown();
    bool Ready() const { return m_ready; }

    // Renders into `target` (bound by this call).
    void Render(Scene& scene, const Camera& camera, Framebuffer& target, const RenderSettings& rs);

    // First-person viewmodel, drawn after the world with a 54-degree camera and
    // a cleared depth buffer, matching Source's viewmodel pass.
    void SetViewModel(class Mesh* mesh, const Mat4& model, const Material& material, float fov = 54.0f);
    void ClearViewModel() { m_viewmodel.active = false; }

    // Debug lines (world space), drawn on top during the next Render().
    void AddLine(const Vec3& a, const Vec3& b, const Vec3& color);
    void AddWireBox(const Mat4& world, const Vec3& center, const Vec3& size, const Vec3& color);
    void AddWireSphere(const Vec3& center, float radius, const Vec3& color);

    // CPU picking against mesh triangles of renderable objects.
    static PickHit Pick(Scene& scene, const Ray& ray);

    int DrawCalls() const { return m_drawCalls; }
    int CulledDraws() const { return m_culled; }

private:
    void DrawSky(const Camera& cam, Scene& scene, const Vec3& sunDir, const Vec3& sunColor);
    void DrawGrid(const Camera& cam);
    void FlushLines(const Camera& cam);
    void ShadowPass(Scene& scene, const Vec3& lightPos, const Vec3& lightDir,
                    int lightType, float range, float spotAngle, Mat4& lightVP);
    void DrawViewModel(const Camera& cam, Scene& scene);
    void SsaoPass(const Camera& cam, const RenderSettings& rs);
    void PostProcess(Framebuffer& target, const RenderSettings& rs);

    bool m_ready = false;
    Shader m_lit, m_depth, m_sky, m_grid, m_outline, m_line;
    Shader m_post, m_bright, m_blur, m_ssao;
    Framebuffer m_shadow;
    Framebuffer m_hdr, m_bloomA, m_bloomB, m_ao;
    bool m_aoValid = false;   // AO target holds this frame's result
    ViewModelDraw m_viewmodel;
    unsigned int m_emptyVao = 0, m_lineVao = 0, m_lineVbo = 0;
    struct LineVertex { Vec3 p; Vec3 c; };
    std::vector<LineVertex> m_lines;
    int m_drawCalls = 0;
    int m_culled = 0;
};

} // namespace strata
