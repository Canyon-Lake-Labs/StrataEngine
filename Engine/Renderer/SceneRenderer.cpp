// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/SceneRenderer.h"
#include "Renderer/RenderShaders.h"
#include "Renderer/Mesh.h"
#include "Renderer/Texture.h"
#include "Assets/AssetManager.h"
#include "Scene/Scene.h"
#include "Core/Log.h"
#include <glad/gl.h>
#include <algorithm>

namespace strata {

namespace {
constexpr int kMaxLights = 8;
constexpr int kShadowRes = 2048;

void SetMat3(const Shader& s, const char* name, const Mat3& m) {
    glUniformMatrix3fv(glGetUniformLocation(s.Id(), name), 1, GL_FALSE, m.m);
}

struct Drawable {
    GameObject* obj;
    MeshRenderer* mr;
    Mesh* mesh;
    Mat4 world;
};

std::vector<Drawable> Collect(Scene& scene, bool forRender) {
    std::vector<Drawable> out;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy()) continue;
        if (forRender && !o->VisibleInHierarchy()) continue;
        auto* mr = o->Get<MeshRenderer>();
        if (!mr || !mr->enabled) continue;
        Mesh* mesh = AssetManager::Get().GetMesh(mr->meshPath);
        if (!mesh || !mesh->Uploaded()) continue;
        out.push_back({o, mr, mesh, o->transform.WorldMatrix()});
    }
    return out;
}
} // namespace

SceneRenderer::~SceneRenderer() = default;

bool SceneRenderer::Initialize() {
    bool ok = m_lit.Compile(shaders::kLitVS, shaders::kLitFS, "lit") &&
              m_depth.Compile(shaders::kDepthVS, shaders::kDepthFS, "depth") &&
              m_sky.Compile(shaders::kSkyVS, shaders::kSkyFS, "sky") &&
              m_grid.Compile(shaders::kGridVS, shaders::kGridFS, "grid") &&
              m_outline.Compile(shaders::kOutlineVS, shaders::kOutlineFS, "outline") &&
              m_line.Compile(shaders::kLineVS, shaders::kLineFS, "line");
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

void SceneRenderer::ShadowPass(Scene& scene, const Vec3& lightDir, Mat4& lightVP) {
    auto items = Collect(scene, true);
    AABB b;
    for (auto& d : items) {
        if (!d.mr->castShadows) continue;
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
    Mat4 view = Mat4::LookAt(center - dir * radius * 2.0f, center, up);
    Mat4 proj = Mat4::Ortho(-radius, radius, -radius, radius, 0.1f, radius * 4.0f);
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
        if (!d.mr->castShadows) continue;
        m_depth.SetMat4("uModel", d.world);
        d.mesh->Draw();
        ++m_drawCalls;
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void SceneRenderer::DrawSky(const Camera& cam, Scene& scene) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    m_sky.Bind();
    m_sky.SetMat4("uInvViewProj", cam.ViewProjection().Inverse());
    m_sky.SetVec3("uCamPos", cam.position);
    m_sky.SetVec3("uTop", scene.settings.skyTop);
    m_sky.SetVec3("uHorizon", scene.settings.skyHorizon);
    m_sky.SetVec3("uGround", scene.settings.skyGround);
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

void SceneRenderer::Render(Scene& scene, const Camera& cam, Framebuffer& target, const RenderSettings& rs) {
    if (!m_ready) return;
    m_drawCalls = 0;

    // Gather lights.
    struct L { int type; Vec3 pos, dir, color; float range, spotCos; bool shadow; };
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
        l.shadow = lc->castShadows;
        lights.push_back(l);
    }
    for (size_t i = 0; i < lights.size(); ++i)
        if (lights[i].type == 0 && (shadowIdx < 0 || (lights[i].shadow && !lights[(size_t)shadowIdx].shadow))) shadowIdx = (int)i;

    Mat4 lightVP;
    bool haveShadow = rs.shadows && shadowIdx >= 0;
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    if (haveShadow) ShadowPass(scene, lights[(size_t)shadowIdx].dir, lightVP);

    target.Bind();
    glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (rs.sky && !rs.wireframe) DrawSky(cam, scene);

    // Lit pass.
    Mat4 vp = cam.ViewProjection();
    m_lit.Bind();
    m_lit.SetMat4("uViewProj", vp);
    m_lit.SetMat4("uLightVP", lightVP);
    m_lit.SetVec3("uCamPos", cam.position);
    m_lit.SetVec3("uAmbient", scene.settings.ambient);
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
    for (auto& d : items) {
        const Material& m = d.mr->material;
        m_lit.SetMat4("uModel", d.world);
        SetMat3(m_lit, "uNormalMat", d.world.NormalMatrix());
        m_lit.SetVec3("uAlbedo", rs.wireframe ? Vec3(0.75f, 0.85f, 1.0f) : m.albedo);
        m_lit.SetVec3("uEmissive", m.emissive);
        m_lit.SetFloat("uSpecular", m.specular);
        m_lit.SetFloat("uShininess", m.shininess);
        m_lit.SetFloat("uUVScale", m.uvScale);
        m_lit.SetInt("uReceiveShadow", d.mr->receiveShadows ? 1 : 0);
        Texture* tex = m.texturePath.empty() ? nullptr : AssetManager::Get().GetTexture(m.texturePath);
        if (tex && tex->Id()) { tex->Bind(0); m_lit.SetInt("uUseTex", 1); }
        else m_lit.SetInt("uUseTex", 0);
        d.mesh->Draw();
        ++m_drawCalls;
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_CULL_FACE);

    if (rs.grid) DrawGrid(cam);

    // Selection outline (inverted hull).
    if (rs.outline && !scene.Selection().empty()) {
        glCullFace(GL_FRONT);
        m_outline.Bind();
        m_outline.SetMat4("uViewProj", vp);
        m_outline.SetVec3("uColor", Vec3(1.0f, 0.62f, 0.12f));
        for (auto& d : items) {
            if (!scene.IsSelected(d.obj)) continue;
            m_outline.SetMat4("uModel", d.world);
            SetMat3(m_outline, "uNormalMat", d.world.NormalMatrix());
            float w = 0.025f * std::max(1.0f, Length(cam.position - d.world.TransformPoint({0, 0, 0})) * 0.12f);
            m_outline.SetFloat("uWidth", w);
            d.mesh->Draw();
            ++m_drawCalls;
        }
        glCullFace(GL_BACK);
    }

    glDisable(GL_CULL_FACE);
    if (rs.overlays) FlushLines(cam); else m_lines.clear();
    glEnable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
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
