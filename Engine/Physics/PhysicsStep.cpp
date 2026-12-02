// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Fixed-step rigid body pipeline: gather bodies, broadphase, narrowphase,
// sequential-impulse solve, integration, sleeping and write-back.
#include "Physics/Physics.h"
#include "Physics/PhysicsInternal.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <unordered_map>

namespace strata {

namespace {
using phys::ShapeW;
using phys::ManifoldW;

constexpr float kSlop = 0.005f;            // allowed penetration
constexpr float kBaumgarte = 0.1f;
constexpr float kMaxPushSpeed = 1.0f;      // cap on penetration recovery velocity
constexpr float kRestitutionThreshold = 1.0f;
constexpr float kMaxLinearSpeed = 120.0f;
constexpr float kMaxAngularSpeed = 60.0f;  // rad/s
constexpr float kSleepLinear = 0.08f;
constexpr float kSleepAngular = 0.12f;
constexpr float kSleepTime = 0.5f;
constexpr float kTouchSep = 0.01f;
constexpr float kWarmMatchDist = 0.06f;
constexpr float kDefaultFriction = 0.4f;
constexpr float kDefaultRestitution = 0.3f;

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

struct Body {
    GameObject* obj = nullptr;
    Rigidbody* rb = nullptr;
    ShapeW shape;
    bool trigger = false;
    bool dynamic = false;      // has finite mass and responds to contacts
    bool awake = false;        // dynamic and not sleeping: takes part in the solve
    bool lockRot = false;
    float invMass = 0;
    Vec3 invIBody;             // inverse inertia diagonal in the body frame
    Vec3 v, w;                 // linear (m/s) and angular (rad/s) velocity
    Vec3 localOffset;          // shape center relative to the object origin, body frame
    float friction = kDefaultFriction, restitution = kDefaultRestitution;
    int layer = 0;
    uint32_t mask = 0xFFFFFFFFu;
    uint64_t id = 0;
    AABB bb;
    int island = 0;
};

// R * diag(invI) * R^T * x
Vec3 ApplyInvInertia(const Body& b, const Vec3& x) {
    if (!b.awake) return Vec3();
    const Vec3* a = b.shape.axis;
    return a[0] * (Dot(a[0], x) * b.invIBody.x) + a[1] * (Dot(a[1], x) * b.invIBody.y) +
           a[2] * (Dot(a[2], x) * b.invIBody.z);
}

struct ContactPt {
    Vec3 ra, rb;               // lever arms from the body centers
    Vec3 p;
    float sep = 0;
    float massN = 0, massT1 = 0, massT2 = 0;
    float bias = 0;            // minimum allowed normal velocity
    float vn0 = 0;             // normal speed before solving (restitution)
    float jn = 0, jt1 = 0, jt2 = 0;
};

struct Contact {
    int a = -1, b = -1;        // body indices; b == -1 is the floor plane
    Vec3 n, t1, t2;
    float friction = 0, restitution = 0;
    int count = 0;
    ContactPt pts[phys::kMaxManifoldPoints];
    std::pair<uint64_t, uint64_t> key;
};

int Find(std::vector<int>& p, int x) {
    while (p[x] != x) { p[x] = p[p[x]]; x = p[x]; }
    return x;
}
} // namespace

void PhysicsWorld::Step(Scene& scene, float dt) {
    const SceneSettings& S = scene.settings;
    if (!(dt > 0) || !std::isfinite(dt)) return;

    // ---- Gather bodies (scene order = deterministic order) -------------------
    std::vector<Body> bodies;
    for (auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (!o->ActiveInHierarchy()) continue;
        Body b;
        if (!phys::BuildShape(*o, b.shape, b.trigger)) continue;
        b.obj = o;
        b.id = o->id.Value();
        b.layer = o->layer & 31;
        b.rb = o->Get<Rigidbody>();
        if (b.rb && !b.rb->enabled) b.rb = nullptr;
        Quat q = b.shape.q;
        b.localOffset = q.Conjugate() * (b.shape.c - o->transform.WorldPosition());
        if (b.rb) {
            b.mask = b.rb->collisionMask;
            b.friction = std::max(0.0f, b.rb->friction);
            b.restitution = Clamp(b.rb->restitution, 0.0f, 1.0f);
            if (!Finite(b.rb->velocity)) b.rb->velocity = {};
            if (!Finite(b.rb->angularVelocity)) b.rb->angularVelocity = {};
            // A CharacterController moves its owner kinematically; the body is only an obstacle.
            auto* cc = o->Get<CharacterController>();
            bool character = cc && cc->enabled;
            if (!character && !b.rb->isStatic && b.rb->mass > 1e-6f && std::isfinite(b.rb->mass)) {
                b.dynamic = true;
                b.invMass = 1.0f / b.rb->mass;
                b.lockRot = b.rb->lockRotation;
                float m = b.rb->mass;
                if (b.shape.sphere) {
                    float i = 0.4f * m * b.shape.r * b.shape.r;
                    b.invIBody = Vec3(1 / i, 1 / i, 1 / i);
                } else {
                    Vec3 e = b.shape.half * 2.0f;
                    b.invIBody = Vec3(12 / (m * (e.y * e.y + e.z * e.z)), 12 / (m * (e.x * e.x + e.z * e.z)),
                                      12 / (m * (e.x * e.x + e.y * e.y)));
                }
                if (b.lockRot) b.invIBody = Vec3();
            }
        }
        bodies.push_back(b);
    }
    const int N = (int)bodies.size();
    m_stats.bodies = N;
    m_stats.dynamicBodies = 0;

    // ---- Sleep bookkeeping: wake bodies that something else moved ----------
    for (auto& b : bodies) {
        if (!b.dynamic) continue;
        Persist& ps = m_persist[b.id];
        Transform& t = b.obj->transform;
        bool moved = LengthSq(t.position - ps.lastPos) > 1e-8f || LengthSq(t.euler - ps.lastEuler) > 1e-6f ||
                     LengthSq(b.rb->velocity - ps.lastVel) > 1e-8f ||
                     LengthSq(b.rb->angularVelocity - ps.lastAng) > 1e-6f;
        if (moved) { ps.asleep = false; ps.sleepTime = 0; }
        b.awake = !ps.asleep;
        b.v = b.awake ? b.rb->velocity : Vec3();
        b.w = b.awake ? b.rb->angularVelocity * DEG2RAD : Vec3();
        if (b.lockRot) b.w = {};
        ++m_stats.dynamicBodies;
    }

    // ---- Velocity integration (gravity, damping, clamps) -------------------
    for (auto& b : bodies) {
        if (!b.awake) continue;
        if (b.rb->useGravity) b.v += S.gravity * (b.rb->gravityScale * dt);
        b.v = b.v * std::max(0.0f, 1.0f - b.rb->drag * dt);
        b.w = b.w * std::max(0.0f, 1.0f - b.rb->angularDrag * dt);
        float sp = Length(b.v);
        if (sp > kMaxLinearSpeed) b.v = b.v * (kMaxLinearSpeed / sp);
        float wp = Length(b.w);
        if (wp > kMaxAngularSpeed) b.w = b.w * (kMaxAngularSpeed / wp);
    }

    // ---- Broadphase: sweep along x over speculative AABBs ------------------
    for (auto& b : bodies) {
        Vec3 ext = b.shape.sphere ? Vec3(b.shape.r, b.shape.r, b.shape.r)
                                  : Abs(b.shape.axis[0]) * b.shape.half.x + Abs(b.shape.axis[1]) * b.shape.half.y +
                                        Abs(b.shape.axis[2]) * b.shape.half.z;
        Vec3 pad = Vec3(1, 1, 1) * (phys::kSpeculativeMargin + 0.001f);
        b.bb = AABB(b.shape.c - ext - pad, b.shape.c + ext + pad);
    }
    std::vector<int> order(N);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return bodies[x].bb.min.x < bodies[y].bb.min.x; });
    std::vector<std::pair<int, int>> pairs;
    for (int i = 0; i < N; ++i) {
        const Body& A = bodies[order[i]];
        for (int j = i + 1; j < N; ++j) {
            const Body& B = bodies[order[j]];
            if (B.bb.min.x > A.bb.max.x) break;
            if (A.bb.min.y > B.bb.max.y || B.bb.min.y > A.bb.max.y) continue;
            if (A.bb.min.z > B.bb.max.z || B.bb.min.z > A.bb.max.z) continue;
            pairs.emplace_back(std::min(order[i], order[j]), std::max(order[i], order[j]));
        }
    }
    std::sort(pairs.begin(), pairs.end());

    // ---- Narrowphase ------------------------------------------------------
    std::vector<Contact> contacts;
    std::set<std::pair<uint64_t, uint64_t>> nowTouching;
    std::vector<CollisionEvent> events;
    std::vector<int> uf(N);
    std::iota(uf.begin(), uf.end(), 0);

    // ---- Joints: resolve bodies, capture reference frames, share islands ----
    struct JointC {
        Joint* j; int a, b;
        Vec3 rA, rB, posErr, aW, angErr;
        float theta = 0;
    };
    std::vector<JointC> joints;
    std::set<std::pair<int, int>> jointPairs;
    {
        std::unordered_map<const GameObject*, int> idxOf;
        for (int i = 0; i < N; ++i) idxOf[bodies[i].obj] = i;
        for (int i = 0; i < N; ++i) {
            Joint* j = bodies[i].obj->Get<Joint>();
            if (!j || !j->enabled) continue;
            int bi = -1;
            if (!j->connected.empty()) {
                GameObject* o = scene.Find(j->connected);
                auto it = o ? idxOf.find(o) : idxOf.end();
                if (it == idxOf.end() || it->second == i) continue;
                bi = it->second;
            }
            if (!bodies[i].dynamic && (bi < 0 || !bodies[bi].dynamic)) continue;
            const Transform& ta = bodies[i].obj->transform;
            Vec3 axis = SafeNormalize(j->axis, Vec3(0, 1, 0));
            if (!j->initialized) {
                Quat qa = ta.WorldRotation();
                Vec3 pw = ta.WorldMatrix().TransformPoint(j->anchor);
                Vec3 axW = qa * axis;
                Vec3 perp = std::fabs(axW.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
                perp = SafeNormalize(Cross(axW, perp), Vec3(1, 0, 0));
                j->refA = qa.Conjugate() * perp;
                if (bi >= 0) {
                    const Transform& tb = bodies[bi].obj->transform;
                    Quat qb = tb.WorldRotation();
                    j->anchorB = tb.WorldMatrix().Inverse().TransformPoint(pw);
                    j->axisB = qb.Conjugate() * axW;
                    j->refB = qb.Conjugate() * perp;
                    j->relRot = qa.Conjugate() * qb;
                } else {
                    j->worldAnchor = pw; j->worldAxis = axW; j->refB = perp;
                    j->relRot = qa.Conjugate();
                }
                j->initialized = true;
            }
            JointC c; c.j = j; c.a = i; c.b = bi;
            joints.push_back(c);
            if (bi >= 0) {
                jointPairs.insert({std::min(i, bi), std::max(i, bi)});
                if (bodies[i].dynamic && bodies[bi].dynamic) uf[Find(uf, i)] = Find(uf, bi);
            }
        }
    }

    auto addTouch = [&](Body& A, Body& B, const Vec3& n, bool trig) {
        auto key = std::make_pair(std::min(A.id, B.id), std::max(A.id, B.id));
        if (nowTouching.insert(key).second && !m_touching.count(key))
            events.push_back(CollisionEvent{A.obj, B.obj, n, trig});
    };

    for (auto [i, j] : pairs) {
        if (jointPairs.count({std::min(i, j), std::max(i, j)})) continue;   // jointed bodies don't collide
        Body& A = bodies[i];
        Body& B = bodies[j];
        bool trig = A.trigger || B.trigger;
        if (!trig && !A.dynamic && !B.dynamic) continue;           // static-static never interacts
        if (!(((A.mask >> B.layer) & 1u) && ((B.mask >> A.layer) & 1u))) continue;
        ManifoldW m;
        if (!phys::Collide(A.shape, B.shape, m) || m.count == 0) continue;
        float minSep = m.pts[0].sep;
        for (int k = 1; k < m.count; ++k) minSep = std::min(minSep, m.pts[k].sep);
        if (trig) {
            if (minSep <= 0) addTouch(A, B, m.n, true);
            continue;
        }
        if (minSep <= kTouchSep) addTouch(A, B, m.n, false);
        Contact c;
        c.a = i; c.b = j;
        c.n = m.n;
        c.count = m.count;
        c.key = {A.id, B.id};
        for (int k = 0; k < m.count; ++k) { c.pts[k].p = m.pts[k].p; c.pts[k].sep = m.pts[k].sep; }
        // A flat face manifold reduces to its support centroid. Sequential impulses at
        // four corners otherwise inject tiny asymmetric torques into resting stacks. The
        // centroid still sits off the body center for an overhanging box, so tipping remains.
        if (c.count > 2 && std::fabs(c.n.y) > 0.9f) {
            Vec3 avg; float minSep = c.pts[0].sep;
            for (int k = 0; k < c.count; ++k) { avg += c.pts[k].p; minSep = std::min(minSep, c.pts[k].sep); }
            avg = avg * (1.0f / (float)c.count);
            c.pts[0].p = avg; c.pts[0].sep = minSep; c.count = 1;
        }
        c.friction = std::sqrt(A.friction * B.friction);
        c.restitution = std::max(A.restitution, B.restitution);
        contacts.push_back(c);
        if (A.dynamic && B.dynamic) uf[Find(uf, i)] = Find(uf, j);
    }
    if (S.floorEnabled) {
        for (int i = 0; i < N; ++i) {
            Body& A = bodies[i];
            if (!A.dynamic || A.trigger) continue;
            ManifoldW m;
            if (!phys::CollidePlane(A.shape, S.floorY, m) || m.count == 0) continue;
            Contact c;
            c.a = i; c.b = -1;
            c.n = m.n;
            c.count = m.count;
            c.key = {A.id, 0};
            for (int k = 0; k < m.count; ++k) { c.pts[k].p = m.pts[k].p; c.pts[k].sep = m.pts[k].sep; }
            if (c.count > 2) {
                Vec3 avg; float minSep = c.pts[0].sep;
                for (int k = 0; k < c.count; ++k) { avg += c.pts[k].p; minSep = std::min(minSep, c.pts[k].sep); }
                avg = avg * (1.0f / (float)c.count);
                c.pts[0].p = avg; c.pts[0].sep = minSep; c.count = 1;
            }
            c.friction = std::sqrt(A.friction * std::max(0.0f, S.floorFriction));
            c.restitution = std::max(A.restitution, S.floorRestitution);
            contacts.push_back(c);
        }
    }

    // ---- Islands: wake sleepers touched by awake bodies --------------------
    {
        std::vector<char> islandAwake(N, 0);
        for (int i = 0; i < N; ++i) if (bodies[i].awake) islandAwake[Find(uf, i)] = 1;
        for (int i = 0; i < N; ++i) {
            Body& b = bodies[i];
            if (!b.dynamic || b.awake || !islandAwake[Find(uf, i)]) continue;
            b.awake = true;
            Persist& ps = m_persist[b.id];
            ps.asleep = false;
            ps.sleepTime = 0;
        }
    }
    // Floor contacts first, then pairs in scene order; the in-order Gauss-Seidel sweep then
    // propagates support up a stack.
    std::stable_partition(contacts.begin(), contacts.end(), [](const Contact& c) { return c.b < 0; });
    // Contacts where nothing can move are dropped.
    contacts.erase(std::remove_if(contacts.begin(), contacts.end(), [&](const Contact& c) {
        return !bodies[c.a].awake && (c.b < 0 || !bodies[c.b].awake);
    }), contacts.end());

    // ---- Contact setup + warm start ---------------------------------------
    auto bodyVel = [&](int idx, const Vec3& r) {
        if (idx < 0) return Vec3();
        const Body& b = bodies[idx];
        return b.v + Cross(b.w, r);
    };
    auto invMassOf = [&](int idx) { return idx >= 0 && bodies[idx].awake ? bodies[idx].invMass : 0.0f; };
    auto applyImpulse = [&](int idx, const Vec3& P, const Vec3& r, float sign) {
        if (idx < 0 || !bodies[idx].awake) return;
        Body& b = bodies[idx];
        b.v += P * (sign * b.invMass);
        b.w += ApplyInvInertia(b, Cross(r, P)) * sign;
    };
    auto effMass = [&](const Contact& c, const ContactPt& p, const Vec3& d) {
        float k = invMassOf(c.a) + invMassOf(c.b);
        if (c.a >= 0) { Vec3 rn = Cross(p.ra, d); k += Dot(Cross(ApplyInvInertia(bodies[c.a], rn), p.ra), d); }
        if (c.b >= 0) { Vec3 rn = Cross(p.rb, d); k += Dot(Cross(ApplyInvInertia(bodies[c.b], rn), p.rb), d); }
        return k > 1e-9f ? 1.0f / k : 0.0f;
    };

    for (auto& c : contacts) {
        Vec3 ref = std::fabs(c.n.x) < 0.7f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
        c.t1 = Normalize(Cross(c.n, ref));
        c.t2 = Cross(c.n, c.t1);
        auto old = m_cache.find(c.key);
        for (int k = 0; k < c.count; ++k) {
            ContactPt& p = c.pts[k];
            p.ra = p.p - bodies[c.a].shape.c;
            p.rb = c.b >= 0 ? p.p - bodies[c.b].shape.c : Vec3();
            p.massN = effMass(c, p, c.n);
            p.massT1 = effMass(c, p, c.t1);
            p.massT2 = effMass(c, p, c.t2);
            Vec3 rv = bodyVel(c.a, p.ra) - bodyVel(c.b, p.rb);
            p.vn0 = Dot(rv, c.n);
            if (p.sep > 0) p.bias = -p.sep / dt;                    // speculative: may close the gap, no more
            else p.bias = std::min(kMaxPushSpeed, kBaumgarte * std::max(0.0f, -p.sep - kSlop) / dt);
            if (old != m_cache.end()) {
                float best = kWarmMatchDist;
                for (auto& q : old->second.pts) {
                    float d = Length(q.p - p.p);
                    if (d < best) {
                        best = d;
                        p.jn = q.jn;
                        p.jt1 = Dot(q.jt, c.t1);
                        p.jt2 = Dot(q.jt, c.t2);
                    }
                }
            }
            Vec3 P = c.n * p.jn + c.t1 * p.jt1 + c.t2 * p.jt2;
            applyImpulse(c.a, P, p.ra, 1);
            applyImpulse(c.b, P, p.rb, -1);
        }
    }

    // ---- Joint pre-step: current anchors and errors ------------------------
    const float jointBeta = 0.2f / std::max(dt, 1e-4f);
    for (auto& c : joints) {
        Joint& j = *c.j;
        const Body& A = bodies[c.a];
        const Transform& ta = A.obj->transform;
        Quat qa = ta.WorldRotation(), qb;
        Vec3 pA = ta.WorldMatrix().TransformPoint(j.anchor), pB, bW;
        if (c.b >= 0) {
            const Transform& tb = bodies[c.b].obj->transform;
            qb = tb.WorldRotation();
            pB = tb.WorldMatrix().TransformPoint(j.anchorB);
            bW = qb * j.axisB;
            c.rB = pB - bodies[c.b].shape.c;
        } else {
            pB = j.worldAnchor; bW = j.worldAxis; c.rB = Vec3();
        }
        c.rA = pA - A.shape.c;
        c.posErr = pA - pB;
        c.aW = SafeNormalize(qa * SafeNormalize(j.axis, Vec3(0, 1, 0)), Vec3(0, 1, 0));
        if (j.jointType == JointType::Fixed) {
            Quat qd = qb * j.relRot.Conjugate();
            Quat dq = qd * qa.Conjugate();
            float sg = dq.w < 0 ? -1.0f : 1.0f;
            c.angErr = Vec3(dq.x, dq.y, dq.z) * (2.0f * sg);
        } else {
            c.angErr = Cross(c.aW, bW);
            Vec3 ra = qa * j.refA, rb = c.b >= 0 ? qb * j.refB : j.refB;
            c.theta = std::atan2(Dot(Cross(ra, rb), c.aW), Dot(ra, rb)) * RAD2DEG;
        }
    }
    auto solveLin = [&](const JointC& c, const Vec3& d, float bias) {
        float k = invMassOf(c.a) + invMassOf(c.b);
        k += Dot(Cross(ApplyInvInertia(bodies[c.a], Cross(c.rA, d)), c.rA), d);
        if (c.b >= 0) k += Dot(Cross(ApplyInvInertia(bodies[c.b], Cross(c.rB, d)), c.rB), d);
        if (k < 1e-9f) return;
        float cdot = Dot(bodyVel(c.a, c.rA) - bodyVel(c.b, c.rB), d);
        Vec3 P = d * (-(cdot - bias) / k);
        applyImpulse(c.a, P, c.rA, 1);
        applyImpulse(c.b, P, c.rB, -1);
    };
    auto wOf = [&](int idx) { return idx >= 0 ? bodies[idx].w : Vec3(); };
    auto solveAng = [&](const JointC& c, const Vec3& d, float bias, float lo, float hi) {
        Vec3 ia = ApplyInvInertia(bodies[c.a], d);
        Vec3 ib = c.b >= 0 ? ApplyInvInertia(bodies[c.b], d) : Vec3();
        float k = Dot(d, ia) + Dot(d, ib);
        if (k < 1e-9f) return;
        float cdot = Dot(wOf(c.a) - wOf(c.b), d);
        float lam = std::min(hi, std::max(lo, -(cdot - bias) / k));
        if (bodies[c.a].awake) bodies[c.a].w += ia * lam;
        if (c.b >= 0 && bodies[c.b].awake) bodies[c.b].w -= ib * lam;
    };
    const float inf = 1e30f;
    auto solveJoints = [&]() {
        for (auto& c : joints) {
            const Joint& j = *c.j;
            for (int k = 0; k < 3; ++k) {
                Vec3 d = k == 0 ? Vec3(1, 0, 0) : k == 1 ? Vec3(0, 1, 0) : Vec3(0, 0, 1);
                solveLin(c, d, -jointBeta * Dot(c.posErr, d));
            }
            if (j.jointType == JointType::Ball) continue;
            if (j.jointType == JointType::Fixed) {
                for (int k = 0; k < 3; ++k) {
                    Vec3 d = k == 0 ? Vec3(1, 0, 0) : k == 1 ? Vec3(0, 1, 0) : Vec3(0, 0, 1);
                    solveAng(c, d, jointBeta * Dot(c.angErr, d), -inf, inf);
                }
                continue;
            }
            Vec3 ref = std::fabs(c.aW.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
            Vec3 p1 = SafeNormalize(Cross(c.aW, ref), Vec3(1, 0, 0)), p2 = Cross(c.aW, p1);
            solveAng(c, p1, jointBeta * Dot(c.angErr, p1), -inf, inf);
            solveAng(c, p2, jointBeta * Dot(c.angErr, p2), -inf, inf);
            if (j.useLimits) {
                if (c.theta > j.maxAngle)
                    solveAng(c, c.aW, Radians(c.theta - j.maxAngle) * jointBeta, 0.0f, inf);
                else if (c.theta < j.minAngle)
                    solveAng(c, c.aW, Radians(c.theta - j.minAngle) * jointBeta, -inf, 0.0f);
            }
        }
    };

    // ---- Iterations: friction first, then normal ---------------------------
    const int iters = std::max(40, S.solverIterations);
    for (int it = 0; it < iters; ++it) {
        solveJoints();
        for (auto& c : contacts) {
            for (int k = 0; k < c.count; ++k) {
                ContactPt& p = c.pts[k];
                float maxF = c.friction * p.jn;
                Vec3 rv = bodyVel(c.a, p.ra) - bodyVel(c.b, p.rb);
                float d1 = -Dot(rv, c.t1) * p.massT1;
                float n1 = Clamp(p.jt1 + d1, -maxF, maxF);
                d1 = n1 - p.jt1; p.jt1 = n1;
                Vec3 P = c.t1 * d1;
                applyImpulse(c.a, P, p.ra, 1);
                applyImpulse(c.b, P, p.rb, -1);
                rv = bodyVel(c.a, p.ra) - bodyVel(c.b, p.rb);
                float d2 = -Dot(rv, c.t2) * p.massT2;
                float n2 = Clamp(p.jt2 + d2, -maxF, maxF);
                d2 = n2 - p.jt2; p.jt2 = n2;
                P = c.t2 * d2;
                applyImpulse(c.a, P, p.ra, 1);
                applyImpulse(c.b, P, p.rb, -1);
            }
            for (int k = 0; k < c.count; ++k) {
                ContactPt& p = c.pts[k];
                Vec3 rv = bodyVel(c.a, p.ra) - bodyVel(c.b, p.rb);
                float vn = Dot(rv, c.n);
                float d = -(vn - p.bias) * p.massN;
                float nj = std::max(p.jn + d, 0.0f);
                d = nj - p.jn; p.jn = nj;
                Vec3 P = c.n * d;
                applyImpulse(c.a, P, p.ra, 1);
                applyImpulse(c.b, P, p.rb, -1);
            }
        }
    }

    // ---- Restitution (only for points that actually took an impulse) -------
    for (auto& c : contacts) {
        if (c.restitution <= 0) continue;
        for (int k = 0; k < c.count; ++k) {
            ContactPt& p = c.pts[k];
            if (p.vn0 > -kRestitutionThreshold || p.jn <= 0) continue;
            Vec3 rv = bodyVel(c.a, p.ra) - bodyVel(c.b, p.rb);
            float vn = Dot(rv, c.n);
            float d = -p.massN * (vn + c.restitution * p.vn0);
            float nj = std::max(p.jn + d, 0.0f);
            d = nj - p.jn; p.jn = nj;
            Vec3 P = c.n * d;
            applyImpulse(c.a, P, p.ra, 1);
            applyImpulse(c.b, P, p.rb, -1);
        }
    }

    // ---- Save warm-start cache ---------------------------------------------
    m_cache.clear();
    int pointCount = 0;
    for (auto& c : contacts) {
        CachedManifold& cm = m_cache[c.key];
        for (int k = 0; k < c.count; ++k) {
            const ContactPt& p = c.pts[k];
            cm.pts.push_back({p.p, p.jn, c.t1 * p.jt1 + c.t2 * p.jt2});
            ++pointCount;
        }
    }
    m_stats.contacts = pointCount;
    m_stats.manifolds = (int)contacts.size();

    // ---- Integrate positions + write back ----------------------------------
    for (auto& b : bodies) {
        if (!b.awake) continue;
        Transform& t = b.obj->transform;
        Vec3 c = b.shape.c + b.v * dt;
        // Continuous collision: a body that moves further than its own size in one
        // step is swept against the other solid bodies so it cannot tunnel through.
        {
            float ext = b.shape.sphere ? b.shape.r : std::min(b.shape.half.x, std::min(b.shape.half.y, b.shape.half.z));
            Vec3 d = b.v * dt;
            float travel = Length(d);
            if (ext > 1e-4f && travel > ext) {
                Vec3 dir = d * (1.0f / travel);
                float best = travel;
                for (auto& o : bodies) {
                    if (&o == &b || o.trigger) continue;
                    if (!(((b.mask >> o.layer) & 1u) && ((o.mask >> b.layer) & 1u))) continue;
                    ShapeW g = o.shape;
                    if (g.tri) {} else if (g.sphere) g.r += ext; else g.half = g.half + Vec3(ext, ext, ext);
                    float t = 0;
                    if (phys::RaycastShape(g, b.shape.c, dir, best, t) && t < best) best = t;
                }
                if (best < travel) {
                    float stop = std::max(0.0f, best - phys::kSpeculativeMargin);
                    c = b.shape.c + dir * stop;
                    float vn = Dot(b.v, dir);
                    if (vn > 0) b.v = b.v - dir * vn;   // stop the approach; contacts take over next step
                }
            }
        }
        Quat q = b.shape.q;
        bool rotates = LengthSq(b.w) > 1e-12f;
        if (rotates) {
            Quat dq = Quat(0, b.w.x, b.w.y, b.w.z) * q;
            q = (q + dq * (0.5f * dt)).Normalized();
        }
        if (!Finite(c) || !std::isfinite(q.w)) {   // never let NaN reach the scene
            b.v = b.w = Vec3();
            continue;
        }
        t.SetWorldPosition(c - q * b.localOffset);
        if (rotates) t.SetWorldRotation(q);
        b.rb->velocity = b.v;
        b.rb->angularVelocity = b.w * RAD2DEG;
    }

    // ---- Sleeping: an island sleeps when every member has been still ------
    std::vector<int> still(N, 1);
    for (int i = 0; i < N; ++i) {
        Body& b = bodies[i];
        if (!b.dynamic) continue;
        Persist& ps = m_persist[b.id];
        if (b.awake) {
            bool slow = LengthSq(b.v) < kSleepLinear * kSleepLinear && LengthSq(b.w) < kSleepAngular * kSleepAngular;
            ps.sleepTime = slow ? ps.sleepTime + dt : 0.0f;
        }
        if (!b.awake || ps.sleepTime < kSleepTime) still[Find(uf, i)] = 0;
    }
    m_stats.sleeping = 0;
    for (int i = 0; i < N; ++i) {
        Body& b = bodies[i];
        if (!b.dynamic) continue;
        Persist& ps = m_persist[b.id];
        if (still[Find(uf, i)] && !ps.asleep) {
            ps.asleep = true;
            b.rb->velocity = {};
            b.rb->angularVelocity = {};
            b.v = b.w = Vec3();
        }
        if (ps.asleep) ++m_stats.sleeping;
        ps.lastPos = b.obj->transform.position;
        ps.lastEuler = b.obj->transform.euler;
        ps.lastVel = b.rb->velocity;
        ps.lastAng = b.rb->angularVelocity;
    }

    m_touching = std::move(nowTouching);
    if (m_callback) for (auto& e : events) m_callback(e);
}

} // namespace strata
