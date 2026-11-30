// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include "Renderer/Camera.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/Shader.h"
#include <vector>

namespace strata {

class Scene;
class GameObject;

struct RenderSettings {
    bool wireframe = false;
    bool shadows = true;
    bool grid = true;
    bool outline = true;      // selection outline
    bool sky = true;
    bool overlays = true;     // queued debug lines (colliders, light gizmos)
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

    // Debug lines (world space), drawn on top during the next Render().
    void AddLine(const Vec3& a, const Vec3& b, const Vec3& color);
    void AddWireBox(const Mat4& world, const Vec3& center, const Vec3& size, const Vec3& color);
    void AddWireSphere(const Vec3& center, float radius, const Vec3& color);

    // CPU picking against mesh triangles of renderable objects.
    static PickHit Pick(Scene& scene, const Ray& ray);

    int DrawCalls() const { return m_drawCalls; }

private:
    void DrawSky(const Camera& cam, Scene& scene);
    void DrawGrid(const Camera& cam);
    void FlushLines(const Camera& cam);
    void ShadowPass(Scene& scene, const Vec3& lightDir, Mat4& lightVP);

    bool m_ready = false;
    Shader m_lit, m_depth, m_sky, m_grid, m_outline, m_line;
    Framebuffer m_shadow;
    unsigned int m_emptyVao = 0, m_lineVao = 0, m_lineVbo = 0;
    struct LineVertex { Vec3 p; Vec3 c; };
    std::vector<LineVertex> m_lines;
    int m_drawCalls = 0;
};

} // namespace strata
