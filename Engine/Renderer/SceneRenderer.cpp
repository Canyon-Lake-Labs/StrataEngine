// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/SceneRenderer.h"
#include "Renderer/RenderMath.h"
#include "Renderer/RenderShaders.h"
#include "Renderer/Mesh.h"
#include "Renderer/Texture.h"
#include "Assets/AssetManager.h"
#include "Scene/Scene.h"
#include "Core/Log.h"
#include "Core/DebugTools.h"
#include <glad/gl.h>
#include <algorithm>
#include <cmath>

namespace strata {

namespace {
constexpr int kMaxLights = 8;
constexpr int kShadowRes = 2048;

void SetMat3(const Shader& s, const char* name, const Mat3& m) {
    glUniformMatrix3fv(glGetUniformLocation(s.Id(), name), 1, GL_FALSE, m.m);
}

struct Drawable {
    GameObject* obj;
    Mesh* mesh;
    Mat4 world;
    Material material;
    bool castShadows = true;
    bool receiveShadows = true;
    bool doubleSided = false;
};

std::vector<Drawable> Collect(Scene& scene, bool forRender) {
    std::vector<Drawable> out;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy()) continue;
        if (scene.IsVisgroupHidden(*o)) continue;
        if (forRender && !o->VisibleInHierarchy()) continue;
        Mesh* mesh = nullptr;
        Material material;
        bool cast = true, receive = true, twoSided = false;
        if (auto* terrain = o->Get<DisplacementComponent>()) {
            if (!terrain->enabled) continue;
            terrain->EnsureMesh();
            mesh = terrain->GetMesh();
            material = terrain->material;
            if (mesh && !mesh->Uploaded()) mesh->Upload();
        } else if (auto* mr = o->Get<MeshRenderer>()) {
            if (!mr->enabled) continue;
            mesh = AssetManager::Get().GetMesh(mr->meshPath);
            material = mr->material;
            cast = mr->castShadows;
            receive = mr->receiveShadows;
            twoSided = mr->doubleSided;
        }
        if (!mesh || !mesh->Uploaded()) continue;
        out.push_back({o, mesh, o->transform.WorldMatrix(), material, cast, receive, twoSided});
    }
    return out;
}
} // namespace

void ApplyRenderQuality(RenderSettings& rs, RenderQuality q) {
    switch (q) {
    case RenderQuality::VeryLow:
        rs.shadows = true; rs.shadowResolution = 512; rs.softShadows = false; rs.shadowSoftness = 0.0f;
        rs.ssao = false; rs.bloom = false; rs.fxaa = true; rs.sharpen = false; rs.fog = true;
        rs.ssaoStrength = 0.0f; rs.bloomStrength = 0.16f; rs.exposure = 0.95f;
        break;
    case RenderQuality::Low:
        rs.shadows = true; rs.shadowResolution = 1024; rs.softShadows = false; rs.shadowSoftness = 0.0f;
        rs.ssao = false; rs.bloom = true; rs.fxaa = true; rs.sharpen = false; rs.fog = true;
        rs.ssaoStrength = 0.0f; rs.bloomStrength = 0.22f;
        break;
    case RenderQuality::Medium:
        rs.shadows = true; rs.shadowResolution = 1536; rs.softShadows = true; rs.shadowSoftness = 0.55f;
        rs.ssao = true; rs.ssaoStrength = 0.70f; rs.bloom = true; rs.fxaa = true; rs.sharpen = false; rs.fog = true;
        break;
    case RenderQuality::Ultra:
        rs.shadows = true; rs.shadowResolution = 4096; rs.softShadows = true; rs.shadowSoftness = 1.0f;
        rs.ssao = true; rs.ssaoStrength = 1.0f; rs.bloom = true; rs.fxaa = true; rs.sharpen = true; rs.fog = true;
        break;
    case RenderQuality::High:
    case RenderQuality::Custom:
    default:
        rs.shadows = true; rs.shadowResolution = 2048; rs.softShadows = true; rs.shadowSoftness = 1.0f;
        rs.ssao = true; rs.ssaoStrength = 1.0f; rs.bloom = true; rs.fxaa = true; rs.sharpen = false; rs.fog = true;
        break;
    }
}

SceneRenderer::~SceneRenderer() = default;

bool SceneRenderer::Initialize() {
    bool ok = m_lit.Compile(shaders::kLitVS, shaders::kLitFS, "lit") &&
              m_depth.Compile(shaders::kDepthVS, shaders::kDepthFS, "depth") &&
              m_sky.Compile(shaders::kSkyVS, shaders::kSkyFS, "sky") &&
              m_grid.Compile(shaders::kGridVS, shaders::kGridFS, "grid") &&
              m_outline.Compile(shaders::kOutlineVS, shaders::kOutlineFS, "outline") &&
              m_line.Compile(shaders::kLineVS, shaders::kLineFS, "line") &&
              m_bright.Compile(shaders::kFullscreenVS, shaders::kBrightFS, "bright") &&
              m_blur.Compile(shaders::kFullscreenVS, shaders::kBlurFS, "blur") &&
              m_post.Compile(shaders::kFullscreenVS, shaders::kPostFS, "post") &&
              m_ssao.Compile(shaders::kFullscreenVS, shaders::kSsaoFS, "ssao");
    if (!ok) { STRATA_ERROR("SceneRenderer: shader compilation failed"); return false; }
    m_shadow.Create(kShadowRes, kShadowRes, true);
    glGenVertexArrays(1, &m_emptyVao);
    glGenVertexArrays(1, &m_lineVao);
    glGenBuffers(1, &m_lineVbo);
    glBindVertexArray(m_lineVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), (void*)offsetof(LineVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), (void*)offsetof(LineVertex, c));
    glBindVertexArray(0);
    m_ready = true;
    return true;
}

void SceneRenderer::Shutdown() {
    if (!m_ready) return;
    m_shadow.Destroy();
    m_hdr.Destroy();
    m_bloomA.Destroy();
    m_bloomB.Destroy();
    m_ao.Destroy();
    glDeleteVertexArrays(1, &m_emptyVao);
    glDeleteVertexArrays(1, &m_lineVao);
    glDeleteBuffers(1, &m_lineVbo);
    m_ready = false;
}

void SceneRenderer::AddLine(const Vec3& a, const Vec3& b, const Vec3& c) {
    m_lines.push_back({a, c});
    m_lines.push_back({b, c});
}

void SceneRenderer::AddWireBox(const Mat4& world, const Vec3& center, const Vec3& size, const Vec3& color) {
    Vec3 h = size * 0.5f;
    Vec3 p[8];
    for (int i = 0; i < 8; ++i)
        p[i] = world.TransformPoint(center + Vec3((i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z));
    static const int e[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (auto& k : e) AddLine(p[k[0]], p[k[1]], color);
}

void SceneRenderer::AddWireSphere(const Vec3& c, float r, const Vec3& color) {
    const int n = 32;
    for (int axis = 0; axis < 3; ++axis)
        for (int i = 0; i < n; ++i) {
            float a0 = 6.2831853f * i / n, a1 = 6.2831853f * (i + 1) / n;
            auto pt = [&](float a) {
                float s = std::sin(a) * r, co = std::cos(a) * r;
                return axis == 0 ? Vec3(c.x, c.y + s, c.z + co) : axis == 1 ? Vec3(c.x + s, c.y, c.z + co) : Vec3(c.x + s, c.y + co, c.z);
            };
            AddLine(pt(a0), pt(a1), color);
        }
}

void SceneRenderer::SetViewModel(Mesh* mesh, const Mat4& model, const Material& material, float fov) {
    m_viewmodel.mesh = mesh;
    m_viewmodel.model = model;
    m_viewmodel.material = material;
    m_viewmodel.fov = fov;
    m_viewmodel.active = mesh && mesh->Uploaded();
}

void SceneRenderer::ShadowPass(Scene& scene, const Vec3& lightPos, const Vec3& lightDir,
                                int lightType, float range, float spotAngle, Mat4& lightVP) {
    auto items = Collect(scene, true);
    AABB b;
    for (auto& d : items) {
        if (!d.castShadows) continue;
        const AABB& mb = d.mesh->Bounds();
        for (int i = 0; i < 8; ++i)
            b.Expand(d.world.TransformPoint({(i & 1) ? mb.max.x : mb.min.x, (i & 2) ? mb.max.y : mb.min.y, (i & 4) ? mb.max.z : mb.min.z}));
    }
    Vec3 center(0, 0, 0);
    float radius = 10.0f;
    if (b.min.x <= b.max.x) {
        center = (b.min + b.max) * 0.5f;
        radius = std::min(std::max(Length(b.max - b.min) * 0.5f, 5.0f), 40.0f);
    }
    Vec3 dir = Normalize(lightDir);
    Vec3 up = std::fabs(dir.y) > 0.99f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
    Mat4 view;
    Mat4 proj;
    if (lightType == 2) {
        // Spot shadows use a real perspective shadow camera from the light position.
        view = Mat4::LookAt(lightPos, lightPos + dir, up);
        float fov = Clamp(spotAngle * 1.25f, 4.0f, 140.0f);
        proj = Mat4::Perspective(Radians(fov), 1.0f, 0.05f, std::max(range * 2.0f, 1.0f));
    } else {
        view = Mat4::LookAt(center - dir * radius * 2.0f, center, up);
        proj = Mat4::Ortho(-radius, radius, -radius, radius, 0.1f, radius * 4.0f);
    }
    lightVP = proj * view;

    m_shadow.Bind();
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);
    m_depth.Bind();
    m_depth.SetMat4("uViewProj", lightVP);
    for (auto& d : items) {
        if (!d.castShadows) continue;
        m_depth.SetMat4("uModel", d.world);
        if (d.doubleSided) glDisable(GL_CULL_FACE);
        d.mesh->Draw();
        if (d.doubleSided) glEnable(GL_CULL_FACE);
        ++m_drawCalls; Perf().triangles += (int64_t)d.mesh->Indices().size() / 3;
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void SceneRenderer::DrawSky(const Camera& cam, Scene& scene, const Vec3& sunDir, const Vec3& sunColor) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    m_sky.Bind();
    m_sky.SetMat4("uInvViewProj", cam.ViewProjection().Inverse());
    m_sky.SetVec3("uCamPos", cam.position);
    m_sky.SetVec3("uTop", scene.settings.skyTop);
    m_sky.SetVec3("uHorizon", scene.settings.skyHorizon);
    m_sky.SetVec3("uGround", scene.settings.skyGround);
    m_sky.SetVec3("uSunDir", sunDir);
    m_sky.SetVec3("uSunColor", sunColor);
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void SceneRenderer::DrawGrid(const Camera& cam) {
    float extent = 200.0f;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    m_grid.Bind();
    m_grid.SetMat4("uViewProj", cam.ViewProjection());
    m_grid.SetVec3("uCenter", Vec3(std::floor(cam.position.x), 0, std::floor(cam.position.z)));
    m_grid.SetVec3("uCamPos", cam.position);
    m_grid.SetFloat("uExtent", extent);
    m_grid.SetFloat("uFade", extent * 0.8f);
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void SceneRenderer::FlushLines(const Camera& cam) {
    if (m_lines.empty()) return;
    m_line.Bind();
    m_line.SetMat4("uViewProj", cam.ViewProjection());
    glBindVertexArray(m_lineVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m_lines.size() * sizeof(LineVertex)), m_lines.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, (GLsizei)m_lines.size());
    glBindVertexArray(0);
    m_lines.clear();
}

void SceneRenderer::DrawViewModel(const Camera& cam, Scene& scene) {
    if (!m_viewmodel.active || !m_viewmodel.mesh) return;
    Camera vm = cam;
    vm.orthographic = false;
    vm.fovDeg = m_viewmodel.fov;
    vm.nearZ = 0.01f;
    vm.farZ = 10.0f;

    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    m_lit.Bind();
    m_lit.SetMat4("uViewProj", vm.ViewProjection());
    m_lit.SetMat4("uLightVP", Mat4::Identity());
    m_lit.SetMat4("uModel", m_viewmodel.model);
    SetMat3(m_lit, "uNormalMat", m_viewmodel.model.NormalMatrix());
    m_lit.SetVec3("uCamPos", vm.position);
    m_lit.SetVec3("uAmbient", scene.settings.ambient * 1.2f);
    m_lit.SetVec3("uSkyTop", scene.settings.skyTop);
    m_lit.SetVec3("uSkyHorizon", scene.settings.skyHorizon);
    m_lit.SetVec3("uSkyGround", scene.settings.skyGround);
    m_lit.SetVec3("uFogColor", scene.settings.fogColor);
    m_lit.SetFloat("uFogDensity", 0.0f);
    m_lit.SetFloat("uEnvIntensity", scene.settings.environmentIntensity);
    // A fixed three-quarter light keeps the viewmodel readable without making
    // it depend on where the player is standing in the world.
    m_lit.SetInt("uLightCount", 1);
    m_lit.SetInt("uLightType[0]", 0);
    m_lit.SetVec3("uLightDir[0]", Vec3(-0.3f, -0.55f, -0.78f));
    m_lit.SetVec3("uLightColor[0]", Vec3(2.2f, 2.0f, 1.8f));
    m_lit.SetInt("uShadowLight", -1);
    m_lit.SetInt("uReceiveShadow", 0);
    m_lit.SetFloat("uShadowBias", 0.0012f);
    m_lit.SetFloat("uShadowSoftness", 1.0f);
    m_lit.SetFloat("uFlat", 0.0f);
    m_lit.SetFloat("uSelection", 0.0f);   // never rim-light the viewmodel
    const Material& m = m_viewmodel.material;
    m_lit.SetVec3("uAlbedo", m.albedo);
    m_lit.SetVec3("uEmissive", m.emissive);
    m_lit.SetFloat("uMetallic", m.metallic);
    m_lit.SetFloat("uRoughness", m.roughness);
    m_lit.SetFloat("uUVScale", m.uvScale);
    m_lit.SetInt("uUseTex", 0);
    Texture* tex = m.texturePath.empty() ? nullptr : AssetManager::Get().GetTexture(m.texturePath);
    if (tex && tex->Id()) {
        tex->Bind(0);
        m_lit.SetInt("uTex", 0);
        m_lit.SetInt("uUseTex", 1);
    }
    m_viewmodel.mesh->Draw();
    ++m_drawCalls;
    glEnable(GL_CULL_FACE);
}

void SceneRenderer::SsaoPass(const Camera& cam, const RenderSettings& rs) {
    m_aoValid = false;
    int w = m_hdr.Width(), h = m_hdr.Height();
    if (!rs.ssao || rs.wireframe || rs.ssaoStrength <= 0.0f || !m_hdr.HasDepthTexture() || w < 1 || h < 1) return;
    Mat4 proj = cam.Projection();
    Mat4 inv = proj.Inverse();
    // Degenerate projection (e.g. zero-size ortho): the inverse is non-finite.
    for (int i = 0; i < 16; ++i)
        if (!std::isfinite(inv.m[i]) || !std::isfinite(proj.m[i])) return;
    if (m_ao.Width() != w || m_ao.Height() != h) m_ao.Create(w, h, false, false);
    m_ao.Bind();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClearColor(1, 1, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m_ssao.Bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_hdr.DepthTexture());
    m_ssao.SetInt("uDepth", 0);
    m_ssao.SetMat4("uProj", proj);
    m_ssao.SetMat4("uInvProj", inv);
    m_ssao.SetFloat("uRadius", std::max(rs.ssaoRadius, 0.01f));
    m_ssao.SetFloat("uBias", 0.02f * std::max(rs.ssaoRadius, 0.01f));
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    m_aoValid = true;
}

void SceneRenderer::PostProcess(Framebuffer& target, const RenderSettings& rs) {
    int w = target.Width(), h = target.Height();
    if (w < 1 || h < 1) return;
    int bw = std::max(1, w / 2), bh = std::max(1, h / 2);
    if (m_hdr.Width() != w || m_hdr.Height() != h) m_hdr.Create(w, h, false, true, true);
    if (m_bloomA.Width() != bw || m_bloomA.Height() != bh) {
        m_bloomA.Create(bw, bh, false, true);
        m_bloomB.Create(bw, bh, false, true);
    }

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);

    // Bright pass -> half-resolution bloom.
    m_bloomA.Bind();
    m_bright.Bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_hdr.ColorTexture());
    m_bright.SetInt("uScene", 0);
    m_bright.SetFloat("uThreshold", 0.85f);
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    m_bloomB.Bind();
    m_blur.Bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_bloomA.ColorTexture());
    m_blur.SetInt("uTex", 0);
    m_blur.SetVec2("uDir", {1.0f / (float)bw, 0.0f});
    glDrawArrays(GL_TRIANGLES, 0, 3);

    m_bloomA.Bind();
    m_blur.Bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_bloomB.ColorTexture());
    m_blur.SetInt("uTex", 0);
    m_blur.SetVec2("uDir", {0.0f, 1.0f / (float)bh});
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    // Composite to the final LDR target.
    target.Bind();
    m_post.Bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_hdr.ColorTexture());
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_bloomA.ColorTexture());
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, m_aoValid ? m_ao.ColorTexture() : 0);
    glActiveTexture(GL_TEXTURE0);
    m_post.SetInt("uAO", 2);
    m_post.SetFloat("uAOStrength", m_aoValid ? Clamp(rs.ssaoStrength, 0.0f, 1.0f) : 0.0f);
    m_post.SetInt("uScene", 0);
    m_post.SetInt("uBloom", 1);
    m_post.SetVec2("uTexel", {1.0f / (float)w, 1.0f / (float)h});
    m_post.SetFloat("uExposure", rs.exposure);
    m_post.SetInt("uToneMapper", rs.toneMapper);
    m_post.SetFloat("uBloomStrength", rs.bloom ? rs.bloomStrength : 0.0f);
    m_post.SetFloat("uFXAA", rs.fxaa ? 1.0f : 0.0f);
    m_post.SetFloat("uSharpen", rs.sharpen ? 0.35f : 0.0f);
    m_post.SetFloat("uVignette", 0.16f);
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    // Leave no render-target texture bound: WebGL rejects draws into a framebuffer whose
    // attachment is still bound to any texture unit (feedback loop), unlike desktop GL.
    for (int u = 2; u >= 0; --u) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, 0); }
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

namespace {
// GL_TIME_ELAPSED around Render(); results are read a frame late so the CPU never stalls.
// Unsupported on WebGL, where Perf().gpuMs stays -1.
struct GpuTimer {
#ifndef __EMSCRIPTEN__
    unsigned q[2] = {0, 0};
    int cur = 0;
    bool primed[2] = {false, false}, active = false;
    GpuTimer() {
        if (GLAD_GL_VERSION_3_3 || GLAD_GL_ARB_timer_query) { glGenQueries(2, q); active = q[0] && q[1]; }
    }
    void Begin() {
        if (!active) return;
        int prev = 1 - cur;
        if (primed[prev]) {
            GLuint avail = 0; glGetQueryObjectuiv(q[prev], GL_QUERY_RESULT_AVAILABLE, &avail);
            if (avail) { GLuint64 ns = 0; glGetQueryObjectui64v(q[prev], GL_QUERY_RESULT, &ns); Perf().gpuMs = (float)(ns / 1e6); }
        }
        glBeginQuery(GL_TIME_ELAPSED, q[cur]);
    }
    void End() {
        if (!active) return;
        glEndQuery(GL_TIME_ELAPSED);
        primed[cur] = true; cur = 1 - cur;
    }
#else
    void Begin() {}
    void End() {}
#endif
};
struct GpuScope {
    GpuTimer& t;
    explicit GpuScope(GpuTimer& g) : t(g) { t.Begin(); }
    ~GpuScope() { t.End(); }
};
} // namespace

void SceneRenderer::Render(Scene& scene, const Camera& cam, Framebuffer& target, const RenderSettings& rs) {
    if (!m_ready) return;
    static GpuTimer gpuTimer;
    GpuScope gpuScope(gpuTimer);
    m_drawCalls = 0;
    Perf().BeginFrame();
#ifdef __EMSCRIPTEN__
    // ImGui leaves the previous frame's viewport texture bound; WebGL rejects draws into a
    // framebuffer whose attachment is still bound to a texture unit.
    for (int u = 3; u >= 0; --u) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, 0); }
#endif

    // Gather lights.
    struct L { int type; Vec3 pos, dir, color; float range, spotCos, spotAngle; bool shadow; };
    std::vector<L> lights;
    int shadowIdx = -1;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy()) continue;
        auto* lc = o->Get<LightComponent>();
        if (!lc || !lc->enabled || (int)lights.size() >= kMaxLights) continue;
        L l;
        l.type = (int)lc->lightType;
        l.pos = o->transform.WorldPosition();
        l.dir = o->transform.Forward();
        l.color = lc->color * lc->intensity;
        l.range = lc->range;
        l.spotCos = std::cos(Radians(lc->spotAngleDeg * 0.5f));
        l.spotAngle = lc->spotAngleDeg;
        l.shadow = lc->castShadows;
        lights.push_back(l);
    }
    int dirShadow = -1, spotShadow = -1;
    for (size_t i = 0; i < lights.size(); ++i) {
        if (!lights[i].shadow) continue;
        if (lights[i].type == 0 && dirShadow < 0) dirShadow = (int)i;
        else if (lights[i].type == 2 && spotShadow < 0) spotShadow = (int)i;
    }
    shadowIdx = dirShadow >= 0 ? dirShadow : spotShadow;

    Vec3 sunDir = Vec3(0, 1, 0), sunColor = Vec3(1.0f, 0.96f, 0.88f);
    for (const auto& l : lights) {
        if (l.type == 0) {
            sunDir = SafeNormalize(-l.dir, Vec3(0, 1, 0));
            sunColor = l.color;
            break;
        }
    }

    int shadowRes = Clamp(rs.shadowResolution, 256, 4096);
    if (m_shadow.Width() != shadowRes || m_shadow.Height() != shadowRes)
        m_shadow.Create(shadowRes, shadowRes, true);
    Mat4 lightVP;
    bool haveShadow = rs.shadows && shadowIdx >= 0;
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    if (haveShadow) {
        const L& sl = lights[(size_t)shadowIdx];
        ShadowPass(scene, sl.pos, sl.dir, sl.type, sl.range, sl.spotAngle, lightVP);
    }

    int targetW = target.Width(), targetH = target.Height();
    if (m_hdr.Width() != targetW || m_hdr.Height() != targetH) m_hdr.Create(targetW, targetH, false, true, true);
    m_hdr.Bind();
    glClearColor(0.04f, 0.045f, 0.055f, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (rs.sky && !rs.wireframe) DrawSky(cam, scene, sunDir, sunColor);

    // Lit pass.
    Mat4 vp = cam.ViewProjection();
    m_lit.Bind();
    m_lit.SetMat4("uViewProj", vp);
    m_lit.SetMat4("uLightVP", lightVP);
    m_lit.SetVec3("uCamPos", cam.position);
    m_lit.SetVec3("uAmbient", scene.settings.ambient);
    m_lit.SetVec3("uSkyTop", scene.settings.skyTop);
    m_lit.SetVec3("uSkyHorizon", scene.settings.skyHorizon);
    m_lit.SetVec3("uSkyGround", scene.settings.skyGround);
    m_lit.SetVec3("uFogColor", scene.settings.fogColor);
    m_lit.SetFloat("uFogDensity", rs.fog ? scene.settings.fogDensity : 0.0f);
    m_lit.SetFloat("uEnvIntensity", scene.settings.environmentIntensity);
    m_lit.SetFloat("uShadowBias", rs.shadowBias);
    m_lit.SetFloat("uShadowSoftness", rs.softShadows ? rs.shadowSoftness : 0.0f);
    m_lit.SetInt("uLightCount", (int)lights.size());
    m_lit.SetInt("uShadowLight", haveShadow ? shadowIdx : -1);
    for (size_t i = 0; i < lights.size(); ++i) {
        std::string s = "[" + std::to_string(i) + "]";
        m_lit.SetInt(("uLightType" + s).c_str(), lights[i].type);
        m_lit.SetVec3(("uLightPos" + s).c_str(), lights[i].pos);
        m_lit.SetVec3(("uLightDir" + s).c_str(), lights[i].dir);
        m_lit.SetVec3(("uLightColor" + s).c_str(), lights[i].color);
        m_lit.SetFloat(("uLightRange" + s).c_str(), lights[i].range);
        m_lit.SetFloat(("uLightSpotCos" + s).c_str(), lights[i].spotCos);
    }
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, haveShadow ? m_shadow.DepthTexture() : 0);
    glActiveTexture(GL_TEXTURE0);
    m_lit.SetInt("uShadowMap", 1);
    m_lit.SetInt("uTex", 0);
    m_lit.SetFloat("uFlat", rs.wireframe ? 1.0f : 0.0f);
    if (rs.wireframe) { glPolygonMode(GL_FRONT_AND_BACK, GL_LINE); glDisable(GL_CULL_FACE); }

    auto items = Collect(scene, true);
    // Particles: small emissive spheres, never shadow-casting.
    if (Mesh* ball = AssetManager::Get().GetMesh("builtin:sphere"); ball && ball->Uploaded()) {
        for (auto& up : scene.Objects()) {
            GameObject* o = up.get();
            auto* pe = o->Get<ParticleEmitter>();
            if (!pe || !pe->enabled || pe->particles.empty() || !o->ActiveInHierarchy() || !o->VisibleInHierarchy()) continue;
            for (const Particle& p : pe->particles) {
                float t = Saturate(p.age / std::max(p.life, 1e-4f));
                Material pm;
                pm.albedo = Vec3();
                pm.emissive = pe->startColor + (pe->endColor - pe->startColor) * t;
                float sz = std::max(0.001f, p.size);
                items.push_back({o, ball, Mat4::TRS(p.pos, Quat(), Vec3(sz, sz, sz)), pm, false, false, false});
            }
        }
    }
    const Frustum frustum = Frustum::FromMatrix(cam.ViewProjection());
    m_culled = 0;
    for (auto& d : items) {
        const Material& m = d.material;
        if (rs.frustumCulling && !rs.wireframe && !FrustumIntersectsTransformedAABB(frustum, d.mesh->Bounds(), d.world)) {
            ++m_culled;
            continue;
        }
        m_lit.SetMat4("uModel", d.world);
        SetMat3(m_lit, "uNormalMat", d.world.NormalMatrix());
        m_lit.SetVec3("uAlbedo", rs.wireframe ? Vec3(0.75f, 0.85f, 1.0f) : m.albedo);
        m_lit.SetVec3("uEmissive", m.emissive);
        m_lit.SetFloat("uSpecular", m.specular);
        m_lit.SetFloat("uShininess", m.shininess);
        m_lit.SetFloat("uMetallic", rs.wireframe ? 0.0f : m.metallic);
        m_lit.SetFloat("uRoughness", rs.wireframe ? 1.0f : m.roughness);
        m_lit.SetFloat("uUVScale", m.uvScale);
        m_lit.SetInt("uReceiveShadow", d.receiveShadows ? 1 : 0);
        m_lit.SetFloat("uSelection", (!rs.wireframe && scene.IsSelected(d.obj)) ? 1.0f : 0.0f);
        Texture* tex = m.texturePath.empty() ? nullptr : AssetManager::Get().GetTexture(m.texturePath);
        if (tex && tex->Id()) { tex->Bind(0); m_lit.SetInt("uUseTex", 1); }
        else m_lit.SetInt("uUseTex", 0);
        // Wireframe mode already disables culling for everything.
        bool toggleCull = d.doubleSided && !rs.wireframe;
        if (toggleCull) glDisable(GL_CULL_FACE);
        d.mesh->Draw();
        if (toggleCull) glEnable(GL_CULL_FACE);
        ++m_drawCalls; Perf().triangles += (int64_t)d.mesh->Indices().size() / 3;
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_CULL_FACE);

    if (rs.grid) DrawGrid(cam);

    // Optional selection outline (inverted hull). Skipped for double-sided
    // meshes: with culling off the shell would show through as inner lines.
    if (rs.outline && !scene.Selection().empty()) {
        glCullFace(GL_FRONT);
        m_outline.Bind();
        m_outline.SetMat4("uViewProj", vp);
        m_outline.SetVec3("uColor", Vec3(1.0f, 0.62f, 0.12f));
        for (auto& d : items) {
            if (!scene.IsSelected(d.obj) || d.doubleSided) continue;
            m_outline.SetMat4("uModel", d.world);
            SetMat3(m_outline, "uNormalMat", d.world.NormalMatrix());
            float w = 0.012f * std::max(1.0f, Length(cam.position - d.world.TransformPoint({0, 0, 0})) * 0.08f);
            m_outline.SetFloat("uWidth", w);
            d.mesh->Draw();
            ++m_drawCalls;
        }
        glCullFace(GL_BACK);
    }

    glDisable(GL_CULL_FACE);
    FlushLines(cam);   // callers queue only what they want shown (gizmos obey rs.overlays)
    glEnable(GL_CULL_FACE);

    // SSAO sees the world only. Alpha is then cleared so the viewmodel pass
    // (which writes alpha 1) can be told apart and left un-occluded in post.
    SsaoPass(cam, rs);
    m_hdr.Bind();
    if (m_aoValid) {
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    DrawViewModel(cam, scene);
    PostProcess(target, rs);
}

PickHit SceneRenderer::Pick(Scene& scene, const Ray& ray) {
    PickHit best;
    best.distance = 1e30f;
    for (auto& d : Collect(scene, true)) {
        Mat4 inv = d.world.Inverse();
        Ray local(inv.TransformPoint(ray.origin), inv.TransformDir(ray.direction));
        float t;
        if (!d.mesh->Raycast(local, t)) continue;
        float dist = Dot(d.world.TransformPoint(local.At(t)) - ray.origin, ray.direction);
        if (dist > 0 && dist < best.distance) { best.distance = dist; best.object = d.obj; }
    }
    if (!best.object) best.distance = 0;
    return best;
}

} // namespace strata
