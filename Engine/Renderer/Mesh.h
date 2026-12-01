// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include <vector>
#include <cstdint>
#include <string>

namespace strata {

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 uv;
};

// Indexed triangle mesh. CPU data is retained for picking and physics bounds.
class Mesh {
public:
    Mesh() = default;
    ~Mesh();
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void SetData(std::vector<Vertex> vertices, std::vector<uint32_t> indices);
    void Upload();   // requires a current GL context
    void Draw() const;

    const std::vector<Vertex>& Vertices() const { return m_vertices; }
    const std::vector<uint32_t>& Indices() const { return m_indices; }
    const AABB& Bounds() const { return m_bounds; }
    bool Uploaded() const { return m_vao != 0; }
    void RecomputeNormals();

    // Ray (in mesh local space) vs. triangles. Returns nearest t.
    bool Raycast(const Ray& localRay, float& tOut) const;

    std::string name;

    static Mesh* CreateCube();
    static Mesh* CreateSphere(int segments = 32, int rings = 16);
    static Mesh* CreateCylinder(int segments = 32);
    static Mesh* CreatePlane(int subdivisions = 1);
    static Mesh* CreateViewmodelRifle();
    static Mesh* CreateViewmodelPhysgun();
    static Mesh* CreateViewmodelShotgun();

private:
    void Release();
    std::vector<Vertex> m_vertices;
    std::vector<uint32_t> m_indices;
    AABB m_bounds;
    unsigned int m_vao = 0, m_vbo = 0, m_ebo = 0;
};

} // namespace strata
