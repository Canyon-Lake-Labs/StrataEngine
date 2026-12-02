// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Shape building, queries and the fixed-step driver. The solver is in PhysicsStep.cpp.
#include "Physics/Physics.h"
#include "Physics/PhysicsInternal.h"
#include "Assets/AssetManager.h"
#include "Renderer/Mesh.h"
#include <algorithm>
#include <cmath>

namespace strata {

namespace {
constexpr int kMaxStepsPerUpdate = 8;
constexpr float kMinHalfExtent = 1e-4f;

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
}

namespace phys {

bool BuildShape(const GameObject& o, ShapeW& s, bool& trigger) {
    Mat4 w = o.transform.WorldMatrix();
    Vec3 sc = Abs(o.transform.WorldScale());
    s = ShapeW{};
    s.q = o.transform.WorldRotation().Normalized();
    if (auto* b = o.Get<BoxCollider>()) {
        if (!b->enabled) return false;
        trigger = b->isTrigger;
        s.c = w.TransformPoint(b->center);
        s.half = Abs(b->size) * 0.5f * sc;
    } else if (auto* sp = o.Get<SphereCollider>()) {
        if (!sp->enabled) return false;
        trigger = sp->isTrigger;
        s.sphere = true;
        s.c = w.TransformPoint(sp->center);
        s.r = std::fabs(sp->radius) * std::max({sc.x, sc.y, sc.z});
    } else if (auto* mc = o.Get<MeshCollider>()) {
        if (!mc->enabled) return false;
        trigger = mc->isTrigger;
        Mesh* mesh = AssetManager::Get().GetMesh(mc->meshPath);
        AABB lb = mesh ? mesh->Bounds() : AABB(Vec3(-0.5f), Vec3(0.5f));
        if (!lb.Valid()) return false;
        s.c = w.TransformPoint(lb.Center() + mc->center);
        s.half = lb.Extents() * sc;
        if (mc->meshPath == "builtin:sphere") {
            s.sphere = true;
            s.r = std::max({s.half.x, s.half.y, s.half.z});
        } else if (mesh) {
            // Dynamic bodies get a convex hull; everything else a static triangle mesh.
            auto* rb = o.Get<Rigidbody>();
            bool dyn = rb && rb->enabled && !rb->isStatic && rb->mass > 1e-6f;
            if (dyn) {
                if ((s.hull = GetHull(mesh))) {
                    s.hullScale = sc;
                    s.hullCenter = lb.Center();
                    s.c = w.TransformPoint(lb.Center() + mc->center);
                }
            } else if ((s.tri = GetTriMesh(mesh))) {
                s.W = w;
            }
        }
    } else return false;
    if (s.tri || s.hull) {   // flat meshes (floors, planes) have no thickness; keep the bounds valid
        float mn = kMinHalfExtent * 2;
        s.half = Vec3(std::max(s.half.x, mn), std::max(s.half.y, mn), std::max(s.half.z, mn));
    }
    s.SetFrame();
    if (!Finite(s.c) || !Finite(s.half) || !std::isfinite(s.r) || !std::isfinite(s.q.w)) return false;
    if (s.sphere) return s.r > kMinHalfExtent;
    return s.half.x > kMinHalfExtent && s.half.y > kMinHalfExtent && s.half.z > kMinHalfExtent;
}

} // namespace phys

bool PhysicsWorld::HasCollider(const GameObject& o) {
    return o.Get<BoxCollider>() || o.Get<SphereCollider>() || o.Get<MeshCollider>();
}

AABB PhysicsWorld::ColliderBounds(const GameObject& o) {
    Mat4 w = o.transform.WorldMatrix();
    if (auto* b = o.Get<BoxCollider>()) {
        AABB local(b->center - b->size * 0.5f, b->center + b->size * 0.5f);
        return local.Transformed(w);
    }
    if (auto* s = o.Get<SphereCollider>()) {
        Vec3 sc = o.transform.WorldScale();
        float r = s->radius * std::max({std::fabs(sc.x), std::fabs(sc.y), std::fabs(sc.z)});
        Vec3 c = w.TransformPoint(s->center);
        return AABB(c - Vec3(r, r, r), c + Vec3(r, r, r));
    }
    if (auto* mc = o.Get<MeshCollider>()) {
        Mesh* mesh = AssetManager::Get().GetMesh(mc->meshPath);
        AABB local = mesh ? mesh->Bounds() : AABB(Vec3(-0.5f), Vec3(0.5f));
        local.min += mc->center;
        local.max += mc->center;
        return local.Transformed(w);
    }
    return AABB();
}

void PhysicsWorld::Reset() {
    m_accumulator = 0;
    m_touching.clear();
    m_persist.clear();
    m_cache.clear();
    m_stats = {};
}

void PhysicsWorld::Update(Scene& scene, float dt) {
    float fixed = std::max(scene.settings.fixedTimestep, 1.0f / 240.0f);
    if (!std::isfinite(dt) || dt < 0) dt = 0;
    m_accumulator += std::min(dt, fixed * kMaxStepsPerUpdate);
    int steps = 0;
    while (m_accumulator >= fixed && steps < kMaxStepsPerUpdate) {
        Step(scene, fixed);
        m_accumulator -= fixed;
        ++steps;
    }
    m_stats.steps = steps;
}

bool PhysicsWorld::Raycast(const Scene& scene, const Ray& ray, float maxDist, RaycastHit& hit,
                           const GameObject* ignore) const {
    bool any = false;
    float best = maxDist;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy() || !HasCollider(*o)) continue;
        if (ignore && (o == ignore || o->IsDescendantOf(ignore))) continue;
        float t = 0;
        auto* mc = o->Get<MeshCollider>();
        Mesh* mesh = mc ? AssetManager::Get().GetMesh(mc->meshPath) : nullptr;
        if (mc && mesh) {
            // Use the mesh's local triangles when available.
            Mat4 inv = o->transform.WorldMatrix().Inverse();
            Ray local(inv.TransformPoint(ray.origin), inv.TransformDir(ray.direction));
            float localT = 0;
            if (!mesh->Raycast(local, localT)) continue;
            t = Length(o->transform.WorldMatrix().TransformPoint(local.At(localT)) - ray.origin);
        } else {
            phys::ShapeW s;
            bool trig = false;
            if (!phys::BuildShape(*o, s, trig)) continue;
            if (!phys::RaycastShape(s, ray.origin, ray.direction, best, t)) continue;
        }
        if (t <= best) { best = t; hit = {o, t, ray.At(t)}; any = true; }
    }
    return any;
}

} // namespace strata
