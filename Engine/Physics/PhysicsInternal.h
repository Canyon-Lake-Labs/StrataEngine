// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Internal types shared by the physics narrowphase and solver. Not public API.
#pragma once

#include "Core/Math.h"

namespace strata { class GameObject; }

namespace strata::phys {

constexpr float kSpeculativeMargin = 0.02f;   // contacts are generated this far before touching
constexpr int kMaxManifoldPoints = 4;

// World-space collision shape: an oriented box or a sphere.
struct ShapeW {
    bool sphere = false;
    Vec3 c;                // center
    Vec3 half;             // box half extents
    float r = 0;           // sphere radius
    Quat q;                // orientation
    Vec3 axis[3];          // box axes (world)

    void SetFrame() {
        axis[0] = q * Vec3(1, 0, 0);
        axis[1] = q * Vec3(0, 1, 0);
        axis[2] = q * Vec3(0, 0, 1);
    }
};

struct ContactPoint {
    Vec3 p;            // world position (midway between the surfaces)
    float sep = 0;     // separation; negative = penetration
};

// Normal points from B toward A (A is pushed along +normal).
struct ManifoldW {
    Vec3 n;
    int count = 0;
    ContactPoint pts[kMaxManifoldPoints];
};

// Generates a manifold for A vs B. Returns false when separated by more than the
// speculative margin.
bool Collide(const ShapeW& A, const ShapeW& B, ManifoldW& m);
// Box (or sphere) vs. the plane y = planeY, normal +Y. Normal points from the plane to the shape.
bool CollidePlane(const ShapeW& S, float planeY, ManifoldW& m);

// Ray vs shape; returns the entry distance (0 if the origin is inside).
bool RaycastShape(const ShapeW& S, const Vec3& origin, const Vec3& dir, float maxDist, float& t);

// Builds the simulation shape of an object's collider (box, sphere or MeshCollider
// bounds). Returns false when it has no enabled collider or the shape is degenerate.
bool BuildShape(const GameObject& o, ShapeW& s, bool& trigger);

} // namespace strata::phys
