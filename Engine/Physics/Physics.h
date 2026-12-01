// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Scene/Scene.h"
#include <functional>
#include <set>
#include <utility>
#include <vector>

namespace strata {

struct CollisionEvent {
    GameObject* a = nullptr;
    GameObject* b = nullptr;
    Vec3 normal;           // contact normal pointing from b toward a
    bool trigger = false;  // true when either collider is a trigger (no response applied)
};

struct RaycastHit {
    GameObject* object = nullptr;
    float distance = 0;
    Vec3 point;
};

struct PhysicsStats {
    int bodies = 0;        // objects with a collider
    int dynamicBodies = 0;
    int contacts = 0;      // contacts resolved in the last fixed step
    int steps = 0;         // fixed steps run in the last Update()
};

// Deterministic fixed-timestep rigid body simulation.
//  - Colliders: box and sphere. Boxes are world-axis-aligned (the box is the
//    AABB of the rotated local box). This is an AABB solver, not a convex
//    rigid-body solver: there are no oriented contacts, torques or inertia.
//    The one rotational behavior is targeted edge tipping: a dynamic box
//    (not lockRotation) resting on a static box with its center of mass past
//    the support edge pivots about that edge and slides off. Other
//    rotation only comes from Rigidbody.angularVelocity, integrated as-is.
//  - A collider without a Rigidbody is static. Rigidbody.isStatic does the same.
//  - Layers: A and B collide only if A.mask has bit B.layer and B.mask has bit A.layer.
//    Colliders without a Rigidbody accept every layer.
//  - Triggers report overlap events and never push.
// Iteration order follows scene object order, so results are reproducible.
class PhysicsWorld {
public:
    using Callback = std::function<void(const CollisionEvent&)>;

    void SetCallback(Callback cb) { m_callback = std::move(cb); }
    void Reset() { m_accumulator = 0; m_touching.clear(); m_stats = {}; }

    // Advances by `dt` real seconds using scene.settings.fixedTimestep.
    void Update(Scene& scene, float dt);
    // Exactly one fixed step (also used by tests).
    void Step(Scene& scene, float fixedDt);

    bool Raycast(const Scene& scene, const Ray& ray, float maxDist, RaycastHit& hit) const;

    const PhysicsStats& Stats() const { return m_stats; }

    static AABB ColliderBounds(const GameObject& o);    // world-space bounds, invalid if none
    static bool HasCollider(const GameObject& o);

private:
    struct Body;
    Callback m_callback;
    float m_accumulator = 0;
    std::set<std::pair<uint64_t, uint64_t>> m_touching;
    PhysicsStats m_stats;
};

} // namespace strata
