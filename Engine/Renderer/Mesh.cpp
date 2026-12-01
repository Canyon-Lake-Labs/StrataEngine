// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/Mesh.h"
#include <glad/gl.h>

namespace strata {

Mesh::~Mesh() { Release(); }

void Mesh::Release() {
    if (m_ebo) glDeleteBuffers(1, &m_ebo);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_ebo = m_vbo = m_vao = 0;
}

void Mesh::SetData(std::vector<Vertex> v, std::vector<uint32_t> i) {
    m_vertices = std::move(v);
    m_indices = std::move(i);
    m_bounds = AABB();
    for (const auto& x : m_vertices) m_bounds.Expand(x.position);
}

void Mesh::Upload() {
    Release();
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ebo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m_vertices.size() * sizeof(Vertex)), m_vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m_indices.size() * sizeof(uint32_t)), m_indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glBindVertexArray(0);
}

void Mesh::Draw() const {
    if (!m_vao) return;
    glBindVertexArray(m_vao);
    glDrawElements(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Mesh::RecomputeNormals() {
    for (auto& v : m_vertices) v.normal = Vec3();
    for (size_t i = 0; i + 2 < m_indices.size(); i += 3) {
        Vertex &a = m_vertices[m_indices[i]], &b = m_vertices[m_indices[i + 1]], &c = m_vertices[m_indices[i + 2]];
        Vec3 n = Cross(b.position - a.position, c.position - a.position);
        a.normal += n; b.normal += n; c.normal += n;
    }
    for (auto& v : m_vertices) v.normal = SafeNormalize(v.normal, Vec3(0, 1, 0));
}

bool Mesh::Raycast(const Ray& r, float& tOut) const {
    float tn, tf;
    if (!RayAABB(r, m_bounds, tn, tf)) return false;
    bool hit = false;
    float best = 1e30f;
    for (size_t i = 0; i + 2 < m_indices.size(); i += 3) {
        float t;
        if (RayTriangle(r, m_vertices[m_indices[i]].position, m_vertices[m_indices[i + 1]].position,
                        m_vertices[m_indices[i + 2]].position, t) && t < best) {
            best = t; hit = true;
        }
    }
    // Triangles may be wound either way relative to the viewer; also test reversed.
    if (!hit) {
        for (size_t i = 0; i + 2 < m_indices.size(); i += 3) {
            float t;
            if (RayTriangle(r, m_vertices[m_indices[i + 2]].position, m_vertices[m_indices[i + 1]].position,
                            m_vertices[m_indices[i]].position, t) && t < best) {
                best = t; hit = true;
            }
        }
    }
    if (hit) tOut = best;
    return hit;
}

// --- Primitive generators --------------------------------------------------

namespace {
void AppendBox(std::vector<Vertex>& verts, std::vector<uint32_t>& idx, const Vec3& center, const Vec3& half) {
    struct Face { Vec3 n, u, v; };
    const Face faces[6] = {
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},   {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
    };
    for (const auto& f : faces) {
        uint32_t base = (uint32_t)verts.size();
        const Vec2 uvs[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        const float sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
        for (int k = 0; k < 4; ++k)
            verts.push_back({center + (f.n + f.u * sx[k] + f.v * sy[k]) * half, f.n, uvs[k]});
        idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
}
} // namespace

Mesh* Mesh::CreateCube() {
    struct Face { Vec3 n, u, v; };
    const Face faces[6] = {
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},   {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
    };
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    for (const auto& f : faces) {
        uint32_t base = (uint32_t)verts.size();
        const Vec2 uvs[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        const float sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
        for (int k = 0; k < 4; ++k)
            verts.push_back({(f.n + f.u * sx[k] + f.v * sy[k]) * 0.5f, f.n, uvs[k]});
        idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    auto* m = new Mesh();
    m->name = "builtin:cube";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

Mesh* Mesh::CreateSphere(int seg, int rings) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    for (int y = 0; y <= rings; ++y) {
        float v = (float)y / rings, phi = v * PI;
        for (int x = 0; x <= seg; ++x) {
            float u = (float)x / seg, th = u * TAU;
            Vec3 n(std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th));
            verts.push_back({n * 0.5f, n, {u, 1.0f - v}});
        }
    }
    for (int y = 0; y < rings; ++y)
        for (int x = 0; x < seg; ++x) {
            uint32_t a = y * (seg + 1) + x, b = a + seg + 1;
            idx.insert(idx.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    auto* m = new Mesh();
    m->name = "builtin:sphere";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

Mesh* Mesh::CreateCylinder(int seg) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    for (int x = 0; x <= seg; ++x) {
        float u = (float)x / seg, th = u * TAU;
        Vec3 n(std::cos(th), 0, std::sin(th));
        verts.push_back({{n.x * 0.5f, -0.5f, n.z * 0.5f}, n, {u, 0}});
        verts.push_back({{n.x * 0.5f, 0.5f, n.z * 0.5f}, n, {u, 1}});
    }
    for (int x = 0; x < seg; ++x) {
        uint32_t a = x * 2;
        idx.insert(idx.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
    }
    for (int cap = 0; cap < 2; ++cap) {
        float y = cap ? 0.5f : -0.5f;
        Vec3 n(0, cap ? 1.0f : -1.0f, 0);
        uint32_t c = (uint32_t)verts.size();
        verts.push_back({{0, y, 0}, n, {0.5f, 0.5f}});
        for (int x = 0; x <= seg; ++x) {
            float th = (float)x / seg * TAU;
            verts.push_back({{std::cos(th) * 0.5f, y, std::sin(th) * 0.5f}, n,
                             {std::cos(th) * 0.5f + 0.5f, std::sin(th) * 0.5f + 0.5f}});
        }
        for (int x = 0; x < seg; ++x) {
            if (cap) idx.insert(idx.end(), {c, c + 1 + (uint32_t)x + 1, c + 1 + (uint32_t)x});
            else idx.insert(idx.end(), {c, c + 1 + (uint32_t)x, c + 1 + (uint32_t)x + 1});
        }
    }
    auto* m = new Mesh();
    m->name = "builtin:cylinder";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

Mesh* Mesh::CreatePlane(int sub) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    if (sub < 1) sub = 1;
    for (int z = 0; z <= sub; ++z)
        for (int x = 0; x <= sub; ++x) {
            float u = (float)x / sub, v = (float)z / sub;
            verts.push_back({{u - 0.5f, 0, v - 0.5f}, {0, 1, 0}, {u, v}});
        }
    for (int z = 0; z < sub; ++z)
        for (int x = 0; x < sub; ++x) {
            uint32_t a = z * (sub + 1) + x, b = a + sub + 1;
            idx.insert(idx.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    auto* m = new Mesh();
    m->name = "builtin:plane";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

Mesh* Mesh::CreateViewmodelRifle() {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    // Original low-poly first-person rifle. The muzzle points down -Z.
    AppendBox(verts, idx, {0.0f, 0.0f, -0.02f}, {0.115f, 0.085f, 0.31f});   // receiver
    AppendBox(verts, idx, {0.0f, 0.035f, -0.48f}, {0.035f, 0.035f, 0.30f}); // barrel
    AppendBox(verts, idx, {0.0f, 0.045f, -0.79f}, {0.055f, 0.055f, 0.055f});// muzzle brake
    AppendBox(verts, idx, {0.0f, -0.015f, 0.25f}, {0.075f, 0.065f, 0.16f}); // stock
    AppendBox(verts, idx, {0.0f, -0.17f, 0.13f}, {0.048f, 0.12f, 0.055f}); // grip
    AppendBox(verts, idx, {0.0f, -0.15f, -0.09f}, {0.052f, 0.12f, 0.075f});// magazine
    AppendBox(verts, idx, {0.0f, 0.115f, 0.06f}, {0.022f, 0.035f, 0.07f}); // sight
    AppendBox(verts, idx, {0.0f, 0.11f, -0.28f}, {0.018f, 0.028f, 0.035f});// front sight
    auto* m = new Mesh();
    m->name = "builtin:viewmodel_rifle";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

Mesh* Mesh::CreateViewmodelPhysgun() {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    // Original physics-gun silhouette: chunky body, two prongs and a handle.
    AppendBox(verts, idx, {0.0f, 0.0f, -0.02f}, {0.14f, 0.125f, 0.34f});   // body
    AppendBox(verts, idx, {0.0f, 0.01f, -0.40f}, {0.08f, 0.08f, 0.22f});   // emitter
    AppendBox(verts, idx, {0.18f, 0.02f, -0.43f}, {0.035f, 0.065f, 0.23f}); // right prong
    AppendBox(verts, idx, {-0.18f, 0.02f, -0.43f}, {0.035f, 0.065f, 0.23f});// left prong
    AppendBox(verts, idx, {0.0f, 0.17f, -0.05f}, {0.04f, 0.04f, 0.24f});   // top rail
    AppendBox(verts, idx, {0.0f, -0.20f, 0.13f}, {0.06f, 0.14f, 0.07f});    // grip
    AppendBox(verts, idx, {0.0f, -0.02f, 0.31f}, {0.09f, 0.09f, 0.12f});    // energy cell
    auto* m = new Mesh();
    m->name = "builtin:viewmodel_physgun";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

Mesh* Mesh::CreateViewmodelShotgun() {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    // Original pump-action silhouette: over/under barrel and magazine tube,
    // sliding forend, boxy receiver and a straight stock. Muzzle points down -Z.
    AppendBox(verts, idx, {0.0f, 0.04f, -0.55f}, {0.035f, 0.035f, 0.52f});   // barrel
    AppendBox(verts, idx, {0.0f, -0.035f, -0.50f}, {0.032f, 0.032f, 0.42f}); // magazine tube
    AppendBox(verts, idx, {0.0f, 0.04f, -1.06f}, {0.042f, 0.042f, 0.025f});  // muzzle collar
    AppendBox(verts, idx, {0.0f, -0.035f, -0.62f}, {0.062f, 0.05f, 0.14f});  // pump forend
    AppendBox(verts, idx, {0.0f, 0.0f, 0.0f}, {0.075f, 0.085f, 0.20f});      // receiver
    AppendBox(verts, idx, {0.0f, -0.01f, 0.36f}, {0.06f, 0.075f, 0.18f});    // stock
    AppendBox(verts, idx, {0.0f, -0.045f, 0.58f}, {0.065f, 0.105f, 0.04f});  // butt pad
    AppendBox(verts, idx, {0.0f, -0.15f, 0.06f}, {0.04f, 0.09f, 0.045f});    // grip
    AppendBox(verts, idx, {0.0f, 0.095f, -0.98f}, {0.012f, 0.02f, 0.014f});  // bead sight
    auto* m = new Mesh();
    m->name = "builtin:viewmodel_shotgun";
    m->SetData(std::move(verts), std::move(idx));
    return m;
}

} // namespace strata
