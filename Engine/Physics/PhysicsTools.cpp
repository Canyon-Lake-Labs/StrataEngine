// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Physics/PhysicsTools.h"
#include "Physics/PhysicsInternal.h"
#include "Components/Component.h"
#include "Scene/GameObject.h"
#include "Scene/Scene.h"
#include <algorithm>
#include <cmath>

namespace strata {

namespace {

// Shared sweep: `inflate` turns the target shape into its Minkowski-expanded form, then a ray is cast.
template <typename Inflate>
bool Sweep(const Scene& scene, const Vec3& origin, const Vec3& dirIn, float maxDist, uint32_t mask, ShapeHit& hit,
           const GameObject* ignore, bool includeTriggers, Inflate inflate) {
    Vec3 dir = Normalize(dirIn);
    if (Length(dir) < 1e-6f) return false;
    bool any = false;
    float best = maxDist;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy() || !PhysicsWorld::HasCollider(*o)) continue;
        if (!PhysicsQuery::LayerInMask(o->layer, mask)) continue;
        if (ignore && (o == ignore || o->IsDescendantOf(ignore))) continue;
        phys::ShapeW s;
        bool trig = false;
        if (!phys::BuildShape(*o, s, trig)) continue;
        if (trig && !includeTriggers) continue;
        s.tri = nullptr; s.hull = nullptr;   // casts use the bounding shape of mesh colliders
        inflate(s);
        float t = 0;
        if (!phys::RaycastShape(s, origin, dir, best, t) || t > best) continue;
        best = t;
        hit.object = o; hit.distance = t; hit.point = origin + dir * t;
        // Normal: dominant axis of the impact point in the (un-inflated) box frame, or radial for spheres.
        Vec3 d = hit.point - s.c;
        if (s.sphere) hit.normal = Length(d) > 1e-6f ? Normalize(d) : dir * -1.0f;
        else {
            int bi = 0; float bv = -1;
            for (int i = 0; i < 3; ++i) {
                float h = (&s.half.x)[i] > 1e-6f ? (&s.half.x)[i] : 1e-6f;
                float v = std::fabs(Dot(d, s.axis[i])) / h;
                if (v > bv) { bv = v; bi = i; }
            }
            float sg = Dot(d, s.axis[bi]) >= 0 ? 1.0f : -1.0f;
            hit.normal = s.axis[bi] * sg;
        }
        any = true;
    }
    return any;
}

}  // namespace

namespace PhysicsQuery {

bool RaycastMasked(const Scene& scene, const Ray& ray, float maxDist, uint32_t layerMask, ShapeHit& hit,
                   const GameObject* ignore, bool includeTriggers) {
    return Sweep(scene, ray.origin, ray.direction, maxDist, layerMask, hit, ignore, includeTriggers, [](phys::ShapeW&) {});
}

bool SphereCast(const Scene& scene, const Vec3& origin, const Vec3& dir, float radius, float maxDist,
                uint32_t layerMask, ShapeHit& hit, const GameObject* ignore, bool includeTriggers) {
    radius = std::max(radius, 0.0f);
    return Sweep(scene, origin, dir, maxDist, layerMask, hit, ignore, includeTriggers, [&](phys::ShapeW& s) {
        if (s.sphere) s.r += radius;
        else s.half = s.half + Vec3(radius, radius, radius);
    });
}

bool BoxCast(const Scene& scene, const Vec3& origin, const Vec3& he, const Vec3& dir, float maxDist,
             uint32_t layerMask, ShapeHit& hit, const GameObject* ignore, bool includeTriggers) {
    const Vec3 h(std::fabs(he.x), std::fabs(he.y), std::fabs(he.z));
    return Sweep(scene, origin, dir, maxDist, layerMask, hit, ignore, includeTriggers, [&](phys::ShapeW& s) {
        if (s.sphere) {   // treat as its bounding box
            s.sphere = false; s.half = Vec3(s.r, s.r, s.r); s.q = Quat(); s.SetFrame();
        }
        const Vec3 w[3] = {Vec3(1, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1)};
        for (int i = 0; i < 3; ++i) {
            float add = 0;
            for (int j = 0; j < 3; ++j) add += std::fabs(Dot(s.axis[i], w[j])) * (&h.x)[j];
            (&s.half.x)[i] += add;
        }
    });
}

std::vector<GameObject*> OverlapSphere(const Scene& scene, const Vec3& c, float radius, uint32_t layerMask, bool includeTriggers) {
    std::vector<GameObject*> out;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy() || !PhysicsWorld::HasCollider(*o) || !LayerInMask(o->layer, layerMask)) continue;
        phys::ShapeW s; bool trig = false;
        if (!includeTriggers && phys::BuildShape(*o, s, trig) && trig) continue;
        AABB b = PhysicsWorld::ColliderBounds(*o);
        if (b.min.x > b.max.x) continue;
        Vec3 p(Clamp(c.x, b.min.x, b.max.x), Clamp(c.y, b.min.y, b.max.y), Clamp(c.z, b.min.z, b.max.z));
        if (Length(p - c) <= radius) out.push_back(o);
    }
    return out;
}

}  // namespace PhysicsQuery

// ---------------------------------------------------------------- materials
const std::vector<PhysicsMaterialPreset>& PhysicsMaterialPresets() {
    static const std::vector<PhysicsMaterialPreset> t = {
        {"Default", 0.6f, 0.0f, 0.0f}, {"Ice", 0.03f, 0.05f, 0.0f}, {"Rubber", 0.9f, 0.85f, 0.0f},
        {"Wood", 0.5f, 0.2f, 0.0f},    {"Metal", 0.35f, 0.1f, 0.0f}, {"Stone", 0.8f, 0.05f, 0.0f},
        {"Mud", 1.0f, 0.0f, 0.6f},     {"Bouncy Ball", 0.4f, 0.95f, 0.0f},
    };
    return t;
}

bool ApplyPhysicsMaterial(Rigidbody& rb, const std::string& name) {
    for (const auto& p : PhysicsMaterialPresets()) {
        if (name != p.name) continue;
        rb.friction = p.friction; rb.restitution = p.restitution; rb.drag = p.drag;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- interpolation
void PhysicsInterpolator::Capture(int id, const Vec3& pos, const Quat& rot) {
    for (auto& p : m_poses)
        if (p.id == id) { p.prev = p.cur; p.cur = {pos, rot}; ++p.captures; return; }
    m_poses.push_back({id, {pos, rot}, {pos, rot}, 1});
}

bool PhysicsInterpolator::Sample(int id, float alpha, PoseSample& out) const {
    alpha = Clamp(alpha, 0.0f, 1.0f);
    for (const auto& p : m_poses)
        if (p.id == id) {
            out.position = Lerp(p.prev.position, p.cur.position, alpha);
            out.rotation = Slerp(p.prev.rotation, p.cur.rotation, alpha);
            return true;
        }
    return false;
}

// ---------------------------------------------------------------- debug geometry
namespace {
void Box(const Vec3& c, const Vec3 ax[3], const Vec3& h, const Vec3& col, std::vector<DebugLine>& out) {
    Vec3 p[8];
    for (int i = 0; i < 8; ++i)
        p[i] = c + ax[0] * ((i & 1) ? h.x : -h.x) + ax[1] * ((i & 2) ? h.y : -h.y) + ax[2] * ((i & 4) ? h.z : -h.z);
    static const int e[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
    for (auto& k : e) out.push_back({p[k[0]], p[k[1]], col});
}
void Circle(const Vec3& c, const Vec3& u, const Vec3& v, float r, const Vec3& col, std::vector<DebugLine>& out) {
    const int N = 20;
    Vec3 prev = c + u * r;
    for (int i = 1; i <= N; ++i) {
        float a = 6.2831853f * i / N;
        Vec3 p = c + u * (std::cos(a) * r) + v * (std::sin(a) * r);
        out.push_back({prev, p, col});
        prev = p;
    }
}
}  // namespace

void CollectPhysicsDebugLines(const Scene& scene, const PhysicsDebugOptions& opt, std::vector<DebugLine>& out) {
    const Vec3 kStatic(0.3f, 0.9f, 0.4f), kDynamic(0.3f, 0.6f, 1.0f), kTrigger(1.0f, 0.8f, 0.2f), kJoint(1.0f, 0.4f, 0.8f);
    for (auto& up : scene.Objects()) {
        const GameObject& o = *up;
        if (!o.ActiveInHierarchy()) continue;
        if (PhysicsWorld::HasCollider(o) && (opt.colliders || opt.triggers)) {
            phys::ShapeW s; bool trig = false;
            if (phys::BuildShape(o, s, trig) && (trig ? opt.triggers : opt.colliders)) {
                auto* rb = o.Get<Rigidbody>();
                Vec3 col = trig ? kTrigger : (!rb || rb->isStatic) ? kStatic : kDynamic;
                if (s.sphere) {
                    Circle(s.c, s.axis[0], s.axis[1], s.r, col, out);
                    Circle(s.c, s.axis[1], s.axis[2], s.r, col, out);
                    Circle(s.c, s.axis[0], s.axis[2], s.r, col, out);
                } else Box(s.c, s.axis, s.half, col, out);
            }
        }
        if (opt.velocities)
            if (auto* rb = o.Get<Rigidbody>(); rb && !rb->isStatic && Length(rb->velocity) > 0.05f)
                out.push_back({o.transform.WorldPosition(), o.transform.WorldPosition() + rb->velocity * 0.25f, Vec3(1, 1, 1)});
        if (opt.joints)
            if (auto* j = o.Get<Joint>()) {
                Vec3 a = o.transform.WorldMatrix().TransformPoint(j->anchor);
                const Vec3 x(0.12f, 0, 0), y(0, 0.12f, 0), z(0, 0, 0.12f);
                out.push_back({a - x, a + x, kJoint}); out.push_back({a - y, a + y, kJoint}); out.push_back({a - z, a + z, kJoint});
                if (!j->connected.empty())
                    if (GameObject* other = scene.Find(j->connected)) out.push_back({a, other->transform.WorldPosition(), kJoint});
                if (j->jointType == JointType::Hinge) {
                    Vec3 ax = Normalize(o.transform.WorldRotation() * j->axis);
                    out.push_back({a - ax * 0.4f, a + ax * 0.4f, Vec3(1.0f, 0.7f, 0.9f)});
                }
            }
    }
}

}  // namespace strata
