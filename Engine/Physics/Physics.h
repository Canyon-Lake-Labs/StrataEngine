// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Scene/Scene.h"
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <unordered_map>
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
    int contacts = 0;      // contact points solved in the last fixed step
    int steps = 0;         // fixed steps run in the last Update()
    int sleeping = 0;      // dynamic bodies asleep after the last step
    int manifolds = 0;     // touching shape pairs (non-trigger) in the last step
};

// Deterministic fixed-timestep rigid body simulation (Box3D-inspired, original
// implementation; see docs/runtime.md for scope and limitations).
//  - Shapes: oriented boxes, spheres. MeshCollider uses its mesh bounds as an
//    oriented box ("builtin:sphere" is a sphere) for simulation; Raycast can
//    still use the mesh triangles.
//  - Solver: sequential impulses (normal + 2 friction tangents, restitution,
//    Baumgarte with slop, warm starting), box inertia tensors, quaternion
//    integration, simple per-body sleeping.
//  - A collider without a Rigidbody is static. Rigidbody.isStatic does the same.
//  - Layers: A and B collide only if A.mask has bit B.layer and B.mask has bit A.layer.
//    Colliders without a Rigidbody accept every layer.
//  - Triggers report overlap events and never push.
//  - Orientation is read from the transform every step (scripts may edit it),
//    and written back to transform.euler. Rigidbody.angularVelocity is deg/s.
// Iteration order follows scene object order, so results are reproducible.
class PhysicsWorld {
public:
    using Callback = std::function<void(const CollisionEvent&)>;

    void SetCallback(Callback cb) { m_callback = std::move(cb); }
    void Reset();

    // Advances by `dt` real seconds using scene.settings.fixedTimestep.
    void Update(Scene& scene, float dt);
    // Exactly one fixed step (also used by tests).
    void Step(Scene& scene, float fixedDt);

    // `ignore` (optional) skips that object and its descendants, e.g. the shooter's own body.
    bool Raycast(const Scene& scene, const Ray& ray, float maxDist, RaycastHit& hit,
                 const GameObject* ignore = nullptr) const;

    const PhysicsStats& Stats() const { return m_stats; }

    static AABB ColliderBounds(const GameObject& o);    // world-space bounds, invalid if none
    static bool HasCollider(const GameObject& o);

    // Persistent per-object state (sleep bookkeeping, warm-start cache).
    struct Persist {
        float sleepTime = 0;
        bool asleep = false;
        Vec3 lastPos, lastEuler;   // what we wrote last step; a mismatch means someone moved it
        Vec3 lastVel, lastAng;     // ditto for velocities, to detect external impulses
    };
    struct CachedPoint { Vec3 p; float jn = 0; Vec3 jt; };   // matched by world proximity
    struct CachedManifold { std::vector<CachedPoint> pts; };

private:
    Callback m_callback;
    float m_accumulator = 0;
    std::set<std::pair<uint64_t, uint64_t>> m_touching;
    std::unordered_map<uint64_t, Persist> m_persist;
    std::map<std::pair<uint64_t, uint64_t>, CachedManifold> m_cache;   // key: pair of object ids; floor uses b = 0
    PhysicsStats m_stats;
};

} // namespace strata
