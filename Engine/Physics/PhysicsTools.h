// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Physics queries (shape casts, overlaps, masked raycasts), material presets,
// render interpolation and debug geometry. Pure logic, no ImGui.
#pragma once
#include "Core/Math.h"
#include "Physics/Physics.h"
#include <cstdint>
#include <string>
#include <vector>

namespace strata {

class Scene;
class GameObject;
struct Rigidbody;

constexpr uint32_t kAllLayers = 0xFFFFFFFFu;

struct ShapeHit {
    GameObject* object = nullptr;
    float distance = 0;     // distance travelled by the cast shape's centre
    Vec3 point;             // centre of the cast shape at impact
    Vec3 normal;            // approximate surface normal at impact
};

namespace PhysicsQuery {
// Ray restricted to objects whose layer bit is set in `layerMask`. Triggers are skipped unless includeTriggers.
bool RaycastMasked(const Scene& scene, const Ray& ray, float maxDist, uint32_t layerMask, ShapeHit& hit,
                   const GameObject* ignore = nullptr, bool includeTriggers = false);
// Sphere sweep. Exact against spheres, conservative (rounded corners ignored) against boxes and mesh bounds.
bool SphereCast(const Scene& scene, const Vec3& origin, const Vec3& dir, float radius, float maxDist,
                uint32_t layerMask, ShapeHit& hit, const GameObject* ignore = nullptr, bool includeTriggers = false);
// Axis-aligned box sweep, conservative against rotated targets.
bool BoxCast(const Scene& scene, const Vec3& origin, const Vec3& halfExtents, const Vec3& dir, float maxDist,
             uint32_t layerMask, ShapeHit& hit, const GameObject* ignore = nullptr, bool includeTriggers = false);
// Objects whose collider bounds touch the sphere.
std::vector<GameObject*> OverlapSphere(const Scene& scene, const Vec3& centre, float radius, uint32_t layerMask = kAllLayers,
                                       bool includeTriggers = true);
// True when the two layers may collide under the body's mask (bit i = layer i).
inline bool LayerInMask(int layer, uint32_t mask) { return layer >= 0 && layer < 32 && ((mask >> layer) & 1u); }
}

// Friction / bounciness presets applied to a Rigidbody.
struct PhysicsMaterialPreset { const char* name; float friction, restitution, drag; };
const std::vector<PhysicsMaterialPreset>& PhysicsMaterialPresets();
bool ApplyPhysicsMaterial(Rigidbody& rb, const std::string& name);

// Smooths motion between fixed steps: feed Capture() after every step, then Sample(alpha) when rendering.
struct PoseSample { Vec3 position; Quat rotation; };
class PhysicsInterpolator {
public:
    void Capture(int id, const Vec3& pos, const Quat& rot);       // call once per fixed step
    bool Sample(int id, float alpha, PoseSample& out) const;      // alpha 0..1 between the last two captures
    void Clear() { m_poses.clear(); }
    size_t Count() const { return m_poses.size(); }
private:
    struct Pair { int id; PoseSample prev, cur; int captures; };
    std::vector<Pair> m_poses;
};

// Debug geometry.
struct DebugLine { Vec3 a, b, color; };
struct PhysicsDebugOptions { bool colliders = true, triggers = true, joints = true, velocities = false; };
void CollectPhysicsDebugLines(const Scene& scene, const PhysicsDebugOptions& opt, std::vector<DebugLine>& out);

}  // namespace strata
