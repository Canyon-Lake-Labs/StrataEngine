// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Collision data built from render meshes: a triangle BVH (static level geometry) and a
// convex hull (dynamic props). Internal to the physics module.
#pragma once

#include "Core/Math.h"
#include <vector>
#include <cstdint>

namespace strata { class Mesh; }

namespace strata::phys {

struct TriMesh {
    struct Node {
        AABB box;
        int left = -1, right = -1;      // children (inner node)
        int first = 0, count = 0;       // triangle range (leaf)
    };
    std::vector<Vec3> verts;
    std::vector<uint32_t> tris;         // 3 indices per triangle, reordered by the BVH
    std::vector<Node> nodes;
    AABB bounds;

    void Build(const std::vector<Vec3>& v, const std::vector<uint32_t>& idx);
    // Appends the index of every triangle whose box overlaps `box` (mesh local space).
    void Query(const AABB& box, std::vector<int>& out) const;
    // Nearest hit of a local-space ray; returns false when nothing is hit within maxT.
    bool Raycast(const Vec3& o, const Vec3& d, float maxT, float& t) const;
    int TriangleCount() const { return (int)tris.size() / 3; }
};

struct HullPlane { Vec3 n; float d = 0; };   // outward normal, n.p = d

struct Hull {
    std::vector<Vec3> verts;
    std::vector<HullPlane> planes;
    bool Valid() const { return verts.size() >= 4 && planes.size() >= 4; }
};

// Convex hull of a point set (reduced to at most 48 extreme points). Empty on degenerate input.
Hull BuildHull(const std::vector<Vec3>& points);

// Cached per-mesh data; rebuilt when the mesh's vertex/index counts change.
const TriMesh* GetTriMesh(const Mesh* mesh);
const Hull* GetHull(const Mesh* mesh);

} // namespace strata::phys
