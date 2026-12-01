// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Physics/Physics.h"
#include "Assets/AssetManager.h"
#include "Renderer/Mesh.h"
#include <algorithm>
#include <cmath>

namespace strata {

namespace {
constexpr int kMaxStepsPerUpdate = 8;
constexpr float kSlop = 0.001f;
constexpr float kRestThreshold = 0.6f;   // below this impact speed, restitution is ignored
// Edge tipping (targeted, not a convex solver): a dynamic box whose center sits
// past (or within kTipMargin of) the edge of the static box under it pivots
// about that edge and slides off.
constexpr float kTipMargin = 0.05f;      // fraction of the box half extent counted as "near the edge"
constexpr float kTipRateBase = 60.0f;    // deg/s of pivot spin at the edge
constexpr float kTipRateGain = 240.0f;   // extra deg/s per unit of overhang / half extent
constexpr float kTipSlide = 0.5f;        // m/s horizontal bias toward the open side

enum class Shape { Box, Sphere };
}

struct PhysicsWorld::Body {
    GameObject* obj = nullptr;
    Rigidbody* rb = nullptr;
    Shape shape = Shape::Box;
    bool trigger = false;
    Vec3 center;       // world center
    Vec3 half;         // box half extents (world axes)
    float radius = 0;  // sphere
    float invMass = 0; // 0 = immovable
    uint32_t mask = 0xFFFFFFFFu;
    int layer = 0;
    Vec3 offset;       // collider center minus object origin (world axes)
    // Edge-tipping bookkeeping, rebuilt every step.
    bool supported = false;   // rests on something whose support covers the center of mass
    bool tipping = false;     // rests on a static box edge with the center beyond it
    int tipAxis = 0;          // 0: overhangs along x (pivot about z), 2: along z (pivot about x)
    float tipSign = 0;        // side of the overhang
    float tipOverhang = 0;    // overhang in units of the box half extent along tipAxis
};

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


// Pair test. Normal points from b toward a; depth > 0 when overlapping.
static bool Overlap(Shape sa, const Vec3& ca, const Vec3& ha, float ra,
                    Shape sb, const Vec3& cb, const Vec3& hb, float rb,
                    Vec3& normal, float& depth) {
    if (sa == Shape::Sphere && sb == Shape::Sphere) {
        Vec3 d = ca - cb;
        float dist = Length(d), sum = ra + rb;
        if (dist >= sum) return false;
        normal = dist > 1e-6f ? d / dist : Vec3(0, 1, 0);
        depth = sum - dist;
        return true;
    }
    if (sa == Shape::Box && sb == Shape::Box) {
        Vec3 d = ca - cb;
        Vec3 pen(ha.x + hb.x - std::fabs(d.x), ha.y + hb.y - std::fabs(d.y), ha.z + hb.z - std::fabs(d.z));
        if (pen.x <= 0 || pen.y <= 0 || pen.z <= 0) return false;
        // Resolve along the axis of least penetration; y wins ties so stacking is stable.
        if (pen.y <= pen.x + 1e-5f && pen.y <= pen.z + 1e-5f) { normal = {0, d.y >= 0 ? 1.0f : -1.0f, 0}; depth = pen.y; }
        else if (pen.x <= pen.z) { normal = {d.x >= 0 ? 1.0f : -1.0f, 0, 0}; depth = pen.x; }
        else { normal = {0, 0, d.z >= 0 ? 1.0f : -1.0f}; depth = pen.z; }
        return true;
    }
    // sphere vs box (either order); compute with sphere = s, box = b then flip as needed.
    bool aIsSphere = sa == Shape::Sphere;
    const Vec3& sc = aIsSphere ? ca : cb;
    float sr = aIsSphere ? ra : rb;
    const Vec3& bc = aIsSphere ? cb : ca;
    const Vec3& bh = aIsSphere ? hb : ha;
    Vec3 rel = sc - bc;
    Vec3 closest(Clamp(rel.x, -bh.x, bh.x), Clamp(rel.y, -bh.y, bh.y), Clamp(rel.z, -bh.z, bh.z));
    Vec3 diff = rel - closest;
    float dist = Length(diff);
    Vec3 nSphereFromBox;
    if (dist > 1e-6f) {
        if (dist >= sr) return false;
        nSphereFromBox = diff / dist;
        depth = sr - dist;
    } else {   // sphere center inside the box: leave through the nearest face
        Vec3 pen(bh.x - std::fabs(rel.x), bh.y - std::fabs(rel.y), bh.z - std::fabs(rel.z));
        if (pen.y <= pen.x && pen.y <= pen.z) { nSphereFromBox = {0, rel.y >= 0 ? 1.0f : -1.0f, 0}; depth = pen.y + sr; }
        else if (pen.x <= pen.z) { nSphereFromBox = {rel.x >= 0 ? 1.0f : -1.0f, 0, 0}; depth = pen.x + sr; }
        else { nSphereFromBox = {0, 0, rel.z >= 0 ? 1.0f : -1.0f}; depth = pen.z + sr; }
    }
    normal = aIsSphere ? nSphereFromBox : nSphereFromBox * -1.0f;
    return true;
}

void PhysicsWorld::Update(Scene& scene, float dt) {
    float fixed = std::max(scene.settings.fixedTimestep, 1.0f / 240.0f);
    m_accumulator += std::min(dt, fixed * kMaxStepsPerUpdate);
    int steps = 0;
    while (m_accumulator >= fixed && steps < kMaxStepsPerUpdate) {
        Step(scene, fixed);
        m_accumulator -= fixed;
        ++steps;
    }
    m_stats.steps = steps;
}

void PhysicsWorld::Step(Scene& scene, float dt) {
    const SceneSettings& S = scene.settings;
    std::vector<Body> bodies;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy()) continue;
        Body b;
        b.obj = o;
        b.rb = o->Get<Rigidbody>();
        if (b.rb && !b.rb->enabled) b.rb = nullptr;
        b.layer = o->layer;
        if (auto* bc = o->Get<BoxCollider>()) {
            if (!bc->enabled) continue;
            b.shape = Shape::Box; b.trigger = bc->isTrigger;
        } else if (auto* sc = o->Get<SphereCollider>()) {
            if (!sc->enabled) continue;
            b.shape = Shape::Sphere; b.trigger = sc->isTrigger;
        } else if (auto* mc = o->Get<MeshCollider>()) {
            if (!mc->enabled) continue;
            b.shape = (mc->meshPath == "builtin:sphere") ? Shape::Sphere : Shape::Box;
            b.trigger = mc->isTrigger;
        } else continue;
        if (b.rb) {
            b.mask = b.rb->collisionMask;
            b.invMass = (b.rb->isStatic || b.rb->mass <= 0) ? 0.0f : 1.0f / b.rb->mass;
        }
        bodies.push_back(b);
    }
    m_stats.bodies = (int)bodies.size();
    m_stats.dynamicBodies = 0;

    // Angular integration happens before bounds refresh so a tilting object's
    // new AABB is used by this step.
    for (auto& b : bodies) {
        if (!b.rb || b.invMass == 0 || b.rb->lockRotation) {
            if (b.rb) b.rb->angularVelocity = {};
            continue;
        }
        Vec3& av = b.rb->angularVelocity;
        b.obj->transform.euler += av * dt;
        av = av * std::max(0.0f, 1.0f - b.rb->angularDrag * dt);
        if (LengthSq(av) < 1e-5f) av = {};
    }

    auto refresh = [&](Body& b) {
        AABB bb = ColliderBounds(*b.obj);
        b.center = bb.Center();
        b.half = bb.Extents();
        b.radius = b.half.x;   // sphere bounds are cubic
        b.offset = b.center - b.obj->transform.WorldPosition();
    };
    for (auto& b : bodies) refresh(b);

    // Integrate.
    for (auto& b : bodies) {
        if (b.invMass == 0) { if (b.rb) b.rb->velocity = {}; continue; }
        ++m_stats.dynamicBodies;
        Vec3& v = b.rb->velocity;
        if (b.rb->useGravity) v += S.gravity * dt;
        v = v * std::max(0.0f, 1.0f - b.rb->drag * dt);
        b.center += v * dt;
    }

    int contacts = 0;
    std::set<std::pair<uint64_t, uint64_t>> nowTouching;
    std::vector<CollisionEvent> events;

    auto layerOk = [](const Body& a, const Body& b) {
        return ((a.mask >> b.layer) & 1u) && ((b.mask >> a.layer) & 1u);
    };

    // D rests on O when the contact normal (pointing out of O toward D, y part
    // `ny`) is vertical. Static boxes that D overhangs mark a tipping candidate;
    // anything else holding D up from below (dynamic bodies, spheres) counts as
    // support, so stacks and boxes bridging two platforms are never tipped.
    auto noteSupport = [](Body& D, const Body& O, float ny) {
        if (D.invMass == 0 || !D.rb || D.rb->lockRotation || D.shape != Shape::Box) return;
        if (ny < 0.9f) return;   // not resting on O
        if (O.invMass != 0 || O.shape != Shape::Box) { D.supported = true; return; }
        Vec3 d = D.center - O.center;
        float ox = (std::fabs(d.x) - O.half.x) / std::max(D.half.x, 1e-4f);
        float oz = (std::fabs(d.z) - O.half.z) / std::max(D.half.z, 1e-4f);
        if (ox <= -kTipMargin && oz <= -kTipMargin) { D.supported = true; return; }
        int axis = ox >= oz ? 0 : 2;
        float over = axis == 0 ? ox : oz;
        if (!D.tipping || over > D.tipOverhang) {
            D.tipping = true;
            D.tipAxis = axis;
            D.tipSign = (axis == 0 ? d.x : d.z) >= 0 ? 1.0f : -1.0f;
            D.tipOverhang = over;
        }
    };

    for (int iter = 0; iter < std::max(1, S.solverIterations); ++iter) {
        for (size_t i = 0; i < bodies.size(); ++i) {
            for (size_t j = i + 1; j < bodies.size(); ++j) {
                Body& A = bodies[i];
                Body& B = bodies[j];
                if (A.invMass == 0 && B.invMass == 0) {
                    if (!(A.trigger || B.trigger)) continue;   // static-static never interacts
                }
                if (!layerOk(A, B)) continue;
                // Cheap reject.
                float ra = A.shape == Shape::Sphere ? A.radius : Length(A.half);
                float rb = B.shape == Shape::Sphere ? B.radius : Length(B.half);
                if (LengthSq(A.center - B.center) > (ra + rb) * (ra + rb)) continue;

                Vec3 n; float depth = 0;
                if (!Overlap(A.shape, A.center, A.half, A.radius, B.shape, B.center, B.half, B.radius, n, depth)) continue;

                auto key = std::make_pair(std::min(A.obj->id.Value(), B.obj->id.Value()),
                                          std::max(A.obj->id.Value(), B.obj->id.Value()));
                bool trig = A.trigger || B.trigger;
                if (nowTouching.insert(key).second) {
                    CollisionEvent ev{A.obj, B.obj, n, trig};
                    if (!m_touching.count(key)) events.push_back(ev);
                }
                if (trig) continue;
                ++contacts;

                if (iter == 0) {
                    noteSupport(A, B, n.y);
                    noteSupport(B, A, -n.y);
                }

                float wsum = A.invMass + B.invMass;
                if (wsum <= 0) continue;
                // Positional correction.
                float corr = std::max(depth - kSlop, 0.0f) / wsum;
                A.center += n * (corr * A.invMass);
                B.center -= n * (corr * B.invMass);

                // Impulse along the normal.
                Vec3 va = A.rb ? A.rb->velocity : Vec3();
                Vec3 vb = B.rb ? B.rb->velocity : Vec3();
                Vec3 rv = va - vb;
                float vn = Dot(rv, n);
                if (vn < 0) {
                    float ea = A.rb ? A.rb->restitution : 0.3f, eb = B.rb ? B.rb->restitution : 0.3f;
                    float e = std::max(ea, eb);
                    if (-vn < kRestThreshold) e = 0;
                    float jn = -(1 + e) * vn / wsum;
                    if (A.invMass > 0) A.rb->velocity += n * (jn * A.invMass);
                    if (B.invMass > 0) B.rb->velocity -= n * (jn * B.invMass);
                    // Coulomb friction.
                    Vec3 rv2 = (A.rb ? A.rb->velocity : Vec3()) - (B.rb ? B.rb->velocity : Vec3());
                    Vec3 tangent = rv2 - n * Dot(rv2, n);
                    float tl = Length(tangent);
                    if (tl > 1e-6f) {
                        tangent = tangent / tl;
                        float fa = A.rb ? A.rb->friction : 0.4f, fb = B.rb ? B.rb->friction : 0.4f;
                        float mu = std::sqrt(fa * fb);
                        float jt = std::min(tl / wsum, mu * jn);
                        if (A.invMass > 0) A.rb->velocity -= tangent * (jt * A.invMass);
                        if (B.invMass > 0) B.rb->velocity += tangent * (jt * B.invMass);
                    }
                }
            }
        }
        // Floor plane.
        if (S.floorEnabled) {
            for (auto& b : bodies) {
                if (b.invMass == 0 || b.trigger) continue;
                float bottom = b.center.y - (b.shape == Shape::Sphere ? b.radius : b.half.y);
                if (bottom >= S.floorY) continue;
                b.center.y += S.floorY - bottom;
                b.supported = true;
                Vec3& v = b.rb->velocity;
                if (v.y < 0) {
                    float e = std::max(b.rb->restitution, S.floorRestitution);
                    if (-v.y < kRestThreshold) e = 0;
                    v.y = -v.y * e;
                }
                float mu = std::sqrt(b.rb->friction * S.floorFriction);
                float hs = std::sqrt(v.x * v.x + v.z * v.z);
                if (hs > 1e-6f) {
                    float drop = std::min(hs, mu * std::fabs(S.gravity.y) * dt * 2.0f);
                    float k = (hs - drop) / hs;
                    v.x *= k; v.z *= k;
                }
                ++contacts;
            }
        }
    }

    // Edge tipping: spin about the support edge (applied by the angular
    // integration of the next step) and nudge toward the open side.
    for (auto& b : bodies) {
        if (!b.tipping || b.supported) continue;
        float rate = kTipRateBase + kTipRateGain * std::max(b.tipOverhang, 0.0f);
        Vec3& av = b.rb->angularVelocity;
        Vec3& v = b.rb->velocity;
        if (b.tipAxis == 0) {   // overhangs along x: topple about z (falls toward +x when sign > 0)
            av.z = -b.tipSign * rate;
            if (v.x * b.tipSign < kTipSlide) v.x = b.tipSign * kTipSlide;
        } else {                // overhangs along z: topple about x
            av.x = b.tipSign * rate;
            if (v.z * b.tipSign < kTipSlide) v.z = b.tipSign * kTipSlide;
        }
    }

    // Write back positions; settle tiny residual motion so stacks sleep.
    for (auto& b : bodies) {
        if (b.invMass == 0) continue;
        Vec3& v = b.rb->velocity;
        if (LengthSq(v) < 1e-5f) v = {};
        b.obj->transform.SetWorldPosition(b.center - b.offset);
    }

    m_touching = std::move(nowTouching);
    m_stats.contacts = contacts;
    if (m_callback) for (auto& e : events) m_callback(e);
}

bool PhysicsWorld::Raycast(const Scene& scene, const Ray& ray, float maxDist, RaycastHit& hit) const {
    bool any = false;
    float best = maxDist;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy() || !HasCollider(*o)) continue;
        float t = 0;
        if (auto* sc = o->Get<SphereCollider>()) {
            AABB bb = ColliderBounds(*o);
            Vec3 c = bb.Center();
            float r = bb.Extents().x;
            Vec3 oc = ray.origin - c;
            float b = Dot(oc, ray.direction), cc = Dot(oc, oc) - r * r;
            float disc = b * b - cc;
            if (disc < 0) continue;
            t = -b - std::sqrt(disc);
            if (t < 0) t = -b + std::sqrt(disc);
            if (t < 0) continue;
            (void)sc;
        } else if (o->Get<MeshCollider>()) {
            // Use the mesh's local triangles when possible, falling back to bounds.
            Mesh* mesh = AssetManager::Get().GetMesh(o->Get<MeshCollider>()->meshPath);
            Mat4 inv = o->transform.WorldMatrix().Inverse();
            Ray local(inv.TransformPoint(ray.origin), inv.TransformDir(ray.direction));
            float localT = 0;
            if (mesh) {
                if (!mesh->Raycast(local, localT)) continue;
                t = Length(o->transform.WorldMatrix().TransformPoint(local.At(localT)) - ray.origin);
            } else {
                float tn, tf;
                if (!RayAABB(ray, ColliderBounds(*o), tn, tf)) continue;
                t = tn;
            }
        } else {
            float tn, tf;
            if (!RayAABB(ray, ColliderBounds(*o), tn, tf)) continue;
            t = tn;
        }
        if (t <= best) { best = t; hit = {o, t, ray.At(t)}; any = true; }
    }
    return any;
}

} // namespace strata
