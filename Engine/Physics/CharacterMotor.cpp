// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Physics/CharacterMotor.h"
#include "Physics/PhysicsInternal.h"
#include "Scene/Scene.h"
#include "Scene/GameObject.h"
#include "Platform/Input.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace strata {

namespace {

// ---------------------------------------------------------------- geometry

Vec3 ClosestOnSegment(const Vec3& p, const Vec3& a, const Vec3& b) {
    Vec3 ab = b - a;
    float l2 = Dot(ab, ab);
    if (l2 < 1e-12f) return a;
    return a + ab * Clamp(Dot(p - a, ab) / l2, 0.0f, 1.0f);
}

Vec3 ClosestOnTri(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
    Vec3 ab = b - a, ac = c - a, ap = p - a;
    float d1 = Dot(ab, ap), d2 = Dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    Vec3 bp = p - b;
    float d3 = Dot(ab, bp), d4 = Dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    Vec3 cp = p - c;
    float d5 = Dot(ab, cp), d6 = Dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    float denom = 1.0f / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

struct Box { Vec3 c, half, axis[3]; };
struct Tri { Vec3 a, b, c, n; };
struct Ball { Vec3 c; float r; };

Vec3 ClosestOnBox(const Vec3& p, const Box& B) {
    Vec3 d = p - B.c, q = B.c;
    for (int i = 0; i < 3; ++i) {
        float h = i == 0 ? B.half.x : i == 1 ? B.half.y : B.half.z;
        q += B.axis[i] * Clamp(Dot(d, B.axis[i]), -h, h);
    }
    return q;
}

// Everything the capsule can touch this frame, in world space.
struct World {
    std::vector<Box> boxes;
    std::vector<Ball> balls;
    std::vector<Tri> tris;
    std::vector<GameObject*> boxOwner, ballOwner, triOwner;
    bool floor = false;
    float floorY = 0;
};

struct Contact {
    Vec3 n;              // from the surface toward the capsule axis
    Vec3 p;              // closest point on the surface
    float depth = 0;     // (radius + skin) - distance; > 0 means overlapping the skin
    GameObject* object = nullptr;
};

// Closest-feature contact of a capsule against one convex primitive given the
// closest point `q` on the primitive to segment point `s`.
bool MakeContact(const Vec3& s, const Vec3& q, float rr, const Vec3& fallbackN, Contact& c) {
    Vec3 d = s - q;
    float dist = Length(d);
    c.n = dist > 1e-5f ? d / dist : fallbackN;
    c.p = q;
    c.depth = rr - dist;
    return c.depth > -1e-4f;
}

bool CapsuleVsBox(const Vec3& a, const Vec3& b, float rr, const Box& B, Contact& c) {
    // Alternating projection converges to the closest pair of two convex sets.
    Vec3 s = ClosestOnSegment(B.c, a, b), q;
    for (int k = 0; k < 6; ++k) { q = ClosestOnBox(s, B); s = ClosestOnSegment(q, a, b); }
    q = ClosestOnBox(s, B);
    if (LengthSq(s - q) > 1e-10f) return MakeContact(s, q, rr, Vec3(0, 1, 0), c);
    // Segment point inside the box: push out through the shallowest face.
    Vec3 d = s - B.c;
    float best = 1e30f; Vec3 n(0, 1, 0);
    for (int i = 0; i < 3; ++i) {
        float h = i == 0 ? B.half.x : i == 1 ? B.half.y : B.half.z;
        float x = Dot(d, B.axis[i]);
        float pen = h - std::fabs(x);
        if (pen < best) { best = pen; n = B.axis[i] * (x >= 0 ? 1.0f : -1.0f); }
    }
    c.n = n; c.p = s + n * best; c.depth = rr + best;
    return true;
}

bool CapsuleVsBall(const Vec3& a, const Vec3& b, float rr, const Ball& S, Contact& c) {
    Vec3 s = ClosestOnSegment(S.c, a, b);
    Vec3 d = s - S.c;
    float dist = Length(d);
    c.n = dist > 1e-5f ? d / dist : Vec3(0, 1, 0);
    c.p = S.c + c.n * S.r;
    c.depth = rr + S.r - dist;
    return c.depth > -1e-4f;
}

bool CapsuleVsTri(const Vec3& a, const Vec3& b, float rr, const Tri& T, Contact& c) {
    Vec3 s = ClosestOnSegment((T.a + T.b + T.c) * (1.0f / 3.0f), a, b), q;
    for (int k = 0; k < 6; ++k) { q = ClosestOnTri(s, T.a, T.b, T.c); s = ClosestOnSegment(q, a, b); }
    q = ClosestOnTri(s, T.a, T.b, T.c);
    // A segment crossing the triangle is pushed out through the front face.
    return MakeContact(s, q, rr, T.n, c);
}

// Collects every collider overlapping `region`, skipping the character itself,
// triggers, inactive objects and layers outside the mask.
void GatherWorld(Scene& scene, const GameObject* self, uint32_t mask, const AABB& region, World& w) {
    for (const auto& up : scene.Objects()) {
        GameObject* o = up.get();
        if (o == self || o->pendingDestroy || !o->ActiveInHierarchy()) continue;
        if (self && o->IsDescendantOf(self)) continue;
        if (!(mask & (1u << (o->layer & 31)))) continue;
        phys::ShapeW s; bool trigger = false;
        if (!phys::BuildShape(*o, s, trigger) || trigger) continue;
        if (s.sphere) {
            AABB bb(s.c - Vec3(s.r), s.c + Vec3(s.r));
            if (!bb.Intersects(region)) continue;
            w.balls.push_back({s.c, s.r});
            w.ballOwner.push_back(o);
            continue;
        }
        Vec3 ext = Abs(s.axis[0]) * s.half.x + Abs(s.axis[1]) * s.half.y + Abs(s.axis[2]) * s.half.z;
        AABB bb(s.c - ext, s.c + ext);
        if (!bb.Intersects(region)) continue;
        if (s.tri) {
            std::vector<int> hits;
            s.tri->Query(region.Transformed(s.W.Inverse()), hits);
            for (int ti : hits) {
                const uint32_t* t = &s.tri->tris[ti * 3];
                Tri T;
                T.a = s.W.TransformPoint(s.tri->verts[t[0]]);
                T.b = s.W.TransformPoint(s.tri->verts[t[1]]);
                T.c = s.W.TransformPoint(s.tri->verts[t[2]]);
                Vec3 n = Cross(T.b - T.a, T.c - T.a);
                float nl = Length(n);
                if (nl < 1e-10f) continue;
                T.n = n / nl;
                w.tris.push_back(T);
                w.triOwner.push_back(o);
            }
            continue;
        }
        // Boxes and dynamic hulls (approximated by their bounding box).
        Box B; B.c = s.c; B.half = s.half;
        for (int i = 0; i < 3; ++i) B.axis[i] = s.axis[i];
        w.boxes.push_back(B);
        w.boxOwner.push_back(o);
    }
    const SceneSettings& S = scene.settings;
    if (S.floorEnabled && region.min.y <= S.floorY) { w.floor = true; w.floorY = S.floorY; }
}

// All contacts of capsule (a, b, rr) with the world. Returns the count.
int Overlaps(const World& w, const Vec3& a, const Vec3& b, float rr, Contact* out, int maxOut) {
    int n = 0;
    Contact c;
    auto push = [&](GameObject* o) {
        if (c.depth <= 0) return;
        c.object = o;
        if (n < maxOut) { out[n++] = c; return; }
        int shallow = 0;
        for (int i = 1; i < n; ++i) if (out[i].depth < out[shallow].depth) shallow = i;
        if (c.depth > out[shallow].depth) out[shallow] = c;
    };
    for (size_t i = 0; i < w.boxes.size(); ++i)
        if (CapsuleVsBox(a, b, rr, w.boxes[i], c)) push(w.boxOwner[i]);
    for (size_t i = 0; i < w.balls.size(); ++i)
        if (CapsuleVsBall(a, b, rr, w.balls[i], c)) push(w.ballOwner[i]);
    for (size_t i = 0; i < w.tris.size(); ++i)
        if (CapsuleVsTri(a, b, rr, w.tris[i], c)) push(w.triOwner[i]);
    if (w.floor) {
        float low = std::min(a.y, b.y);
        c.n = Vec3(0, 1, 0);
        c.p = Vec3(a.y <= b.y ? a.x : b.x, w.floorY, a.y <= b.y ? a.z : b.z);
        c.depth = rr - (low - w.floorY);
        push(nullptr);
    }
    return n;
}

Vec3 MoveTowards(const Vec3& from, const Vec3& to, float maxDelta) {
    Vec3 d = to - from;
    float l = Length(d);
    if (l <= maxDelta || l < 1e-9f) return to;
    return from + d * (maxDelta / l);
}

float LengthXZ(const Vec3& v) { return std::sqrt(v.x * v.x + v.z * v.z); }

// Moves a capsule through the world, resolving overlaps after every chunk. Copyable
// so a step-up attempt can be simulated and discarded.
struct Mover {
    const CharacterController* cc = nullptr;
    const World* w = nullptr;
    float cosSlope = 0.64f;
    Vec3 pos, vel;
    bool hitWall = false, hitCeiling = false, touchedGround = false;
    Vec3 groundN = Vec3(0, 1, 0);
    GameObject* groundObj = nullptr;
    int contactCount = 0;
    Vec3 contactP[CharacterController::kMaxContacts], contactN[CharacterController::kMaxContacts];

    // Collision segment. Queries use radius + skinWidth, so the lower sphere is lifted
    // by the skin to keep the feet resting exactly on the ground (walls keep the skin gap).
    void Segment(const Vec3& origin, Vec3& a, Vec3& b) const {
        float r;
        CharacterMotor::CapsuleAt(*cc, origin, a, b, r);
        a.y += std::clamp(cc->skinWidth, 0.0f, r);
    }

    void Record(const Contact& c) {
        if (contactCount < CharacterController::kMaxContacts) {
            contactP[contactCount] = c.p; contactN[contactCount] = c.n; ++contactCount;
        }
    }

    // Pushes the capsule out of everything it overlaps. In groundedMode walkable
    // surfaces push straight up (no creeping down slopes) and steep slopes push
    // horizontally (no climbing them).
    void Resolve(bool groundedMode) {
        float rr = cc->radius + cc->skinWidth;
        for (int iter = 0; iter < 4; ++iter) {
            Vec3 a, b;
            Segment(pos, a, b);
            Contact cs[8];
            int n = Overlaps(*w, a, b, rr, cs, 8);
            if (n == 0) return;
            std::sort(cs, cs + n, [](const Contact& x, const Contact& y) { return x.depth > y.depth; });
            Vec3 moved;
            for (int i = 0; i < n; ++i) {
                const Contact& c = cs[i];
                float depth = c.depth - Dot(moved, c.n);
                if (depth <= 1e-5f) continue;
                Vec3 pn = c.n;
                float dist = depth;
                if (c.n.y >= cosSlope) {
                    touchedGround = true;
                    if (groundObj == nullptr || c.n.y > groundN.y) { groundN = c.n; groundObj = c.object; }
                    pn = Vec3(0, 1, 0);
                    dist = depth / std::max(c.n.y, 0.2f);
                } else if (c.n.y < -0.3f) {
                    hitCeiling = true;
                } else {
                    hitWall = true;
                    if (groundedMode && c.n.y > 0) {
                        Vec3 h = SafeNormalize(Vec3(c.n.x, 0, c.n.z), c.n);
                        dist = depth / std::max(Dot(c.n, h), 0.2f);
                        pn = h;
                    }
                }
                pos += pn * dist;
                moved += pn * dist;
                float vn = Dot(vel, pn);
                if (vn < 0) vel -= pn * vn;
                Record(c);
            }
        }
    }

    // Moves by `delta` in chunks no longer than half the radius (no tunneling) and
    // 5 cm, so a deep chunk cannot skip past an edge and get pushed back off it.
    void Move(const Vec3& delta, bool groundedMode) {
        float len = Length(delta);
        if (len < 1e-7f) { Resolve(groundedMode); return; }
        float chunk = std::clamp(cc->radius * 0.5f, 0.01f, 0.05f);
        int steps = std::max(1, (int)std::ceil(len / chunk));
        steps = std::min(steps, 256);
        Vec3 d = delta * (1.0f / (float)steps);
        for (int i = 0; i < steps; ++i) {
            pos += d;
            Resolve(groundedMode);
        }
    }

    // True when walkable ground lies within `probe` below the capsule; fills groundN/groundObj.
    bool ProbeGround(float probe) {
        Vec3 a, b;
        Segment(pos, a, b);
        Contact cs[8];
        int n = Overlaps(*w, a, b, cc->radius + cc->skinWidth + probe, cs, 8);
        bool found = false;
        for (int i = 0; i < n; ++i) {
            if (cs[i].n.y < cosSlope) continue;
            if (!found || cs[i].n.y > groundN.y) { groundN = cs[i].n; groundObj = cs[i].object; }
            found = true;
        }
        return found;
    }
};

GameObject* FindCameraChild(GameObject* o) {
    for (GameObject* c : o->transform.children) {
        if (c->Get<CameraComponent>()) return c;
        if (GameObject* g = FindCameraChild(c)) return g;
    }
    return nullptr;
}

} // namespace

void CharacterMotor::CapsuleAt(const CharacterController& cc, const Vec3& origin, Vec3& a, Vec3& b, float& r) {
    r = std::max(cc.radius, 0.01f);
    float hs = std::max(0.0f, cc.height * 0.5f - r);
    Vec3 base = origin + cc.center;
    a = base - Vec3(0, hs, 0);
    b = base + Vec3(0, hs, 0);
}

void CharacterMotor::Capsule(const CharacterController& cc, Vec3& a, Vec3& b, float& r) {
    Vec3 origin = cc.owner ? cc.owner->transform.WorldPosition() : Vec3();
    CapsuleAt(cc, origin, a, b, r);
}

Vec3 CharacterMotor::Feet(const CharacterController& cc) {
    Vec3 origin = cc.owner ? cc.owner->transform.WorldPosition() : Vec3();
    return origin + cc.center - Vec3(0, cc.height * 0.5f, 0);
}

GameObject* CharacterMotor::FindCamera(Scene& scene, const CharacterController& cc) {
    if (!cc.cameraName.empty()) return scene.Find(cc.cameraName);
    return cc.owner ? FindCameraChild(cc.owner) : nullptr;
}

void CharacterMotor::Teleport(CharacterController& cc, const Vec3& position) {
    if (cc.owner) cc.owner->transform.SetWorldPosition(position);
    cc.velocity = cc.actualVelocity = Vec3();
    cc.lastPosition = position;
    cc.grounded = false;
    cc.groundObject = nullptr;
    cc.jumping = false;
    cc.timeSinceGrounded = 1e3f;
    cc.accumulator = 0;
}

void CharacterMotor::ReadInput(CharacterController& cc, float dt) {
    if (Input::GameplayBlocked()) {
        cc.moveInput = Vec2(); cc.verticalInput = 0;
        cc.sprintInput = cc.crouchInput = cc.jumpHeld = false;
        return;
    }
    auto key = [](Key k) { return Input::IsKeyDown(k) ? 1.0f : 0.0f; };
    cc.moveInput = Vec2(key(Key::D) - key(Key::A), key(Key::W) - key(Key::S));
    cc.sprintInput = Input::IsKeyDown(Key::LeftShift);
    bool fly = cc.mode == CharacterMode::FreeFly || cc.mode == CharacterMode::Spectator;
    cc.crouchInput = !fly && Input::IsKeyDown(Key::LeftControl);
    cc.jumpHeld = Input::IsKeyDown(Key::Space);
    if (!fly && Input::IsKeyPressed(Key::Space)) cc.RequestJump();
    cc.verticalInput = fly ? std::max(key(Key::Space), key(Key::E)) - std::max(key(Key::LeftControl), key(Key::Q)) : 0.0f;
    constexpr float kKeyTurnRate = 120.0f;   // degrees per second for arrow-key look
    cc.targetYaw += (key(Key::Left) - key(Key::Right)) * kKeyTurnRate * dt;
    cc.targetPitch += (key(Key::Up) - key(Key::Down)) * kKeyTurnRate * 0.5f * dt;
    if (Input::IsMouseCaptured()) {
        Vec2 md = Input::MouseDelta();
        cc.targetYaw -= md.x * cc.mouseSensitivity;
        cc.targetPitch -= md.y * cc.mouseSensitivity;
    }
    cc.targetPitch = Clamp(cc.targetPitch, cc.minPitch, cc.maxPitch);
    if (cc.targetYaw > 3600.0f || cc.targetYaw < -3600.0f) {   // keep the float precise
        float wrap = 360.0f * std::floor(cc.targetYaw / 360.0f);
        cc.targetYaw -= wrap; cc.yaw -= wrap;
    }
}

void CharacterMotor::UpdateLook(CharacterController& cc, float dt) {
    cc.targetPitch = Clamp(cc.targetPitch, cc.minPitch, cc.maxPitch);
    if (cc.lookSmoothing <= 0.0f || dt <= 0.0f) {
        cc.yaw = cc.targetYaw;
        cc.pitch = cc.targetPitch;
        return;
    }
    float t = 1.0f - std::exp(-dt / cc.lookSmoothing);
    cc.yaw += (cc.targetYaw - cc.yaw) * t;
    cc.pitch += (cc.targetPitch - cc.pitch) * t;
}

namespace {

Vec2 ClampedInput(const CharacterController& cc, float& len) {
    Vec2 mi = cc.moveInput;
    len = std::sqrt(mi.x * mi.x + mi.y * mi.y);
    if (len > 1.0f) { mi = Vec2(mi.x / len, mi.y / len); len = 1.0f; }
    return mi;
}

// One fixed sub-step of a walking mode (first/third person, top-down, custom).
void WalkStep(CharacterController& cc, Mover& m, float h) {
    cc.timeSinceJumpPressed += h;
    if (!cc.grounded) cc.timeSinceGrounded += h;

    // Horizontal velocity: camera-relative wish direction, accel/decel on the ground,
    // Quake-style air control (accelerate toward the wish, never brake momentum).
    float ml;
    Vec2 mi = ClampedInput(cc, ml);
    float wx, wz;
    ViewMoveXZ(cc.mode == CharacterMode::TopDown ? 0.0f : cc.yaw, mi.y, mi.x, wx, wz);
    Vec3 wish(wx, 0, wz);
    cc.inputDir = wish;
    float speed = cc.crouchInput ? cc.crouchSpeed : cc.sprintInput ? cc.sprintSpeed : cc.walkSpeed;
    Vec3 vh(m.vel.x, 0, m.vel.z);
    if (cc.grounded) {
        if (ml > 1e-4f) vh = MoveTowards(vh, wish * speed, cc.acceleration * h);
        else vh = MoveTowards(vh, Vec3(), (cc.deceleration + cc.groundFriction * Length(vh)) * h);
    } else {
        if (ml > 1e-4f) {
            Vec3 dir = wish * (1.0f / ml);
            float add = speed * ml - Dot(vh, dir);
            if (add > 0) vh += dir * std::min(add, cc.airAcceleration * h);
        }
        vh *= std::max(0.0f, 1.0f - cc.airFriction * h);
    }

    // Jump (buffered, coyote time, optional air jumps) and gravity.
    float vy0 = cc.grounded ? 0.0f : m.vel.y;
    if (cc.timeSinceJumpPressed <= cc.jumpBuffer) {
        bool ground = cc.grounded || cc.timeSinceGrounded <= cc.coyoteTime;
        bool air = !ground && cc.airJumpsUsed < cc.maxAirJumps;
        if (ground || air) {
            vy0 = std::sqrt(2.0f * cc.gravity * std::max(cc.jumpHeight, 0.0f));
            cc.jumping = true;
            cc.grounded = false;
            cc.timeSinceJumpPressed = cc.timeSinceGrounded = 1e3f;
            if (air) ++cc.airJumpsUsed;
        }
    }
    float vy1 = 0;
    if (!cc.grounded) {
        if (cc.jumping && cc.readInput && !cc.jumpHeld && vy0 > 0) {   // released early: cut the jump
            vy0 *= cc.jumpCutMultiplier;
            cc.jumping = false;
        }
        vy1 = std::max(vy0 - cc.gravity * h, -cc.maxFallSpeed);
    }

    Vec3 start = m.pos;
    bool wasGrounded = cc.grounded;
    m.hitWall = m.hitCeiling = false;
    if (cc.grounded) {
        // Walk along the ground plane so slopes keep full speed and do not launch.
        float sp = Length(vh);
        Vec3 along = ProjectOnPlane(vh, cc.groundNormal);
        float al = Length(along);
        Vec3 disp = al > 1e-6f ? along * (sp * h / al) : Vec3();
        m.vel = vh;
        Mover plain = m;
        plain.Move(disp, true);
        bool stepped = false;
        if (plain.hitWall && cc.stepHeight > 0 && sp > 1e-4f) {
            // Step up: rise, move, settle; keep it only if it got further and landed on walkable ground.
            // The rounded bottom only lands on a step top once it overhangs the edge, so
            // reach at least that far (a sub-step at low speed is too short).
            Mover up = m;
            up.Move(Vec3(0, cc.stepHeight, 0), false);
            float rise = up.pos.y - start.y;
            float sinSlope = std::sqrt(std::max(0.0f, 1.0f - m.cosSlope * m.cosSlope));
            float reachOver = (cc.radius + cc.skinWidth) * (1.0f - sinSlope) + 0.02f;
            up.Move(vh * (std::max(sp * h, reachOver) / sp), true);
            up.touchedGround = false;
            up.Move(Vec3(0, -(rise + cc.skinWidth), 0), true);
            float gained = LengthXZ(up.pos - start) - LengthXZ(plain.pos - start);
            float climbed = up.pos.y - start.y;
            // Only a real climb counts; otherwise the longer reach would speed up wall slides.
            if (up.touchedGround && gained > 1e-4f && climbed > 0.005f && climbed <= cc.stepHeight + 1e-3f) {
                m = up;
                m.vel = vh;
                m.hitWall = false;
                stepped = true;
                cc.steppedUp = true;
            }
        }
        if (!stepped) m = plain;
    } else {
        m.vel = Vec3(vh.x, vy1, vh.z);
        m.Move(Vec3(vh.x * h, (vy0 + vy1) * 0.5f * h, vh.z * h), false);
    }
    cc.hitWall = cc.hitWall || m.hitWall;
    cc.hitCeiling = cc.hitCeiling || m.hitCeiling;
    if (m.vel.y <= 0) cc.jumping = false;

    // Ground: probe just below the capsule; when walking off a ledge or down
    // stairs, snap down by up to snapDistance instead of floating.
    float probe = cc.skinWidth + 0.02f;
    bool ground = m.vel.y <= 0.01f && m.ProbeGround(probe);
    if (!ground && wasGrounded && !cc.jumping && m.vel.y <= 0.01f && cc.snapDistance > 0) {
        Mover s = m;
        s.touchedGround = false;
        s.Move(Vec3(0, -cc.snapDistance, 0), true);
        if (s.touchedGround) {
            m = s;
            ground = m.ProbeGround(probe);
            cc.snapped = ground;
        }
    }
    if (ground && !m.touchedGround) {
        // Found by the probe but not touching yet (landing): settle onto the surface.
        Mover s = m;
        s.Move(Vec3(0, -probe, 0), true);
        if (s.touchedGround) m.pos = s.pos;
    }
    if (ground) {
        cc.grounded = true;
        cc.jumping = false;
        cc.airJumpsUsed = 0;
        cc.timeSinceGrounded = 0;
        m.vel.y = 0;
        cc.groundNormal = m.groundN;
        cc.groundObject = m.groundObj;
    } else {
        cc.grounded = false;
        cc.groundNormal = Vec3(0, 1, 0);
        cc.groundObject = nullptr;
    }
    cc.velocity = m.vel;
}

// One sub-step of FreeFly (collides) or Spectator (passes through everything).
void FlyStep(CharacterController& cc, Mover& m, float h, bool collide) {
    float ml;
    Vec2 mi = ClampedInput(cc, ml);
    Quat rot = Quat::FromEuler(Vec3(cc.pitch, cc.yaw, 0));
    Vec3 wish = rot * Vec3(0, 0, -1) * mi.y + rot * Vec3(1, 0, 0) * mi.x + Vec3(0, cc.verticalInput, 0);
    float wl = Length(wish);
    if (wl > 1.0f) { wish = wish * (1.0f / wl); wl = 1.0f; }
    cc.inputDir = wish;
    float speed = cc.flySpeed * (cc.sprintInput ? 2.5f : 1.0f);
    float scale = std::max(1.0f, speed / std::max(cc.walkSpeed, 0.1f));
    float rate = (wl > 1e-4f ? cc.acceleration : cc.deceleration) * scale;
    m.vel = MoveTowards(m.vel, wish * speed, rate * h);
    m.hitWall = m.hitCeiling = false;
    if (collide) m.Move(m.vel * h, false);
    else m.pos += m.vel * h;
    cc.hitWall = cc.hitWall || m.hitWall;
    cc.hitCeiling = cc.hitCeiling || m.hitCeiling;
    cc.velocity = m.vel;
    cc.grounded = false;
    cc.jumping = false;
    cc.groundNormal = Vec3(0, 1, 0);
    cc.groundObject = nullptr;
}

float WrapDegrees(float a) {
    a = std::fmod(a + 180.0f, 360.0f);
    if (a < 0) a += 360.0f;
    return a - 180.0f;
}

bool WalkingMode(CharacterMode m) {
    return m != CharacterMode::FreeFly && m != CharacterMode::Spectator;
}

} // namespace

void CharacterMotor::Update(Scene& scene, CharacterController& cc, float dt) {
    GameObject* o = cc.owner;
    if (!o || !cc.enabled || dt <= 0.0f) return;
    dt = std::min(dt, kMaxFrameDt);
    Vec3 pos = o->transform.WorldPosition();
    if (!cc.initialized) {
        cc.initialized = true;
        cc.lastPosition = pos;
        cc.spawnPosition = pos;
        cc.yaw = cc.targetYaw = o->transform.euler.y;
        cc.pitch = cc.targetPitch = Clamp(0.0f, cc.minPitch, cc.maxPitch);
    }
    if (cc.respawnOnFall && pos.y < cc.fallResetY) {
        Teleport(cc, cc.spawnPosition);
        pos = cc.spawnPosition;
    }
    UpdateLook(cc, dt);
    cc.hitWall = cc.hitCeiling = cc.steppedUp = cc.snapped = false;

    // Gather nearby colliders once per frame, covering everything this frame can reach.
    bool collide = cc.mode != CharacterMode::Spectator;
    World world;
    if (collide) {
        float topSpeed = std::max({cc.walkSpeed, cc.sprintSpeed, cc.crouchSpeed, cc.flySpeed * 2.5f,
                                   std::sqrt(2.0f * cc.gravity * std::max(cc.jumpHeight, 0.0f))});
        float reach = (Length(cc.velocity) + topSpeed + cc.gravity * dt) * dt
                    + cc.stepHeight + cc.snapDistance + cc.skinWidth + 0.5f;
        Vec3 a, b;
        float r;
        CapsuleAt(cc, pos, a, b, r);
        AABB region(Min(a, b) - Vec3(r + reach), Max(a, b) + Vec3(r + reach));
        GatherWorld(scene, o, cc.collisionMask, region, world);
    }

    Mover m;
    m.cc = &cc;
    m.w = &world;
    m.cosSlope = std::cos(Radians(Clamp(cc.maxSlope, 0.0f, 89.0f)));
    m.pos = pos;
    m.vel = cc.velocity;

    int steps = std::max(1, (int)std::ceil(dt / kMaxStep - 1e-4f));
    float h = dt / (float)steps;
    bool walking = WalkingMode(cc.mode);
    for (int i = 0; i < steps; ++i) {
        m.touchedGround = false;
        m.groundObj = nullptr;
        m.groundN = Vec3(0, 1, 0);
        if (walking) WalkStep(cc, m, h);
        else FlyStep(cc, m, h, collide);
    }
    cc.lastSubsteps = steps;
    cc.lastStepDt = h;
    cc.accumulator = 0;

    o->transform.SetWorldPosition(m.pos);
    cc.actualVelocity = (m.pos - cc.lastPosition) * (1.0f / dt);
    cc.lastPosition = m.pos;
    cc.slopeAngle = Degrees(std::acos(Clamp(cc.groundNormal.y, -1.0f, 1.0f)));
    cc.contactCount = m.contactCount;
    for (int i = 0; i < m.contactCount; ++i) {
        cc.contactPoints[i] = m.contactP[i];
        cc.contactNormals[i] = m.contactN[i];
    }
    Vec3 feet = Feet(cc);
    cc.probeStart = feet;
    cc.probeEnd = feet - Vec3(0, cc.skinWidth + 0.02f + (walking ? cc.snapDistance : 0.0f), 0);

    // Body orientation: first person and fly modes face the look yaw; third person
    // and top-down turn toward the direction of travel; custom leaves it to scripts.
    switch (cc.mode) {
    case CharacterMode::FirstPerson:
    case CharacterMode::FreeFly:
    case CharacterMode::Spectator:
        o->transform.SetWorldRotation(Quat::FromEuler(Vec3(0, WrapDegrees(cc.yaw), 0)));
        break;
    case CharacterMode::ThirdPerson:
    case CharacterMode::TopDown:
        if (LengthXZ(cc.inputDir) > 1e-3f && LengthXZ(m.vel) > 0.1f) {
            Vec3 f = o->transform.Forward();
            float cur = Degrees(std::atan2(-f.x, -f.z));
            float want = Degrees(std::atan2(-m.vel.x, -m.vel.z));
            float t = 1.0f - std::exp(-dt * 12.0f);
            float yaw = WrapDegrees(cur + WrapDegrees(want - cur) * t);
            o->transform.SetWorldRotation(Quat::FromEuler(Vec3(0, yaw, 0)));
        }
        break;
    default:
        break;
    }
}

void CharacterMotor::UpdateCamera(Scene& scene, CharacterController& cc) {
    if (!cc.owner || !cc.enabled || cc.mode == CharacterMode::Custom) return;
    GameObject* cam = FindCamera(scene, cc);
    if (!cam || cam == cc.owner) return;
    Vec3 eye = Feet(cc) + Vec3(0, cc.eyeHeight, 0);
    Quat look = Quat::FromEuler(Vec3(cc.pitch, cc.yaw, 0));
    Vec3 camPos = eye;
    Quat camRot = look;
    if (cc.mode == CharacterMode::ThirdPerson || cc.mode == CharacterMode::TopDown) {
        Vec3 pivot = eye;
        Vec3 boom;
        if (cc.mode == CharacterMode::ThirdPerson) {
            // cameraOffset = (right, up, back) in the look frame.
            pivot = eye + look * Vec3(cc.cameraOffset.x, 0, 0) + Vec3(0, cc.cameraOffset.y, 0);
            boom = look * Vec3(0, 0, std::max(cc.cameraOffset.z, 0.0f));
        } else {
            camRot = Quat::FromEuler(Vec3(-60.0f, 0, 0));
            boom = camRot * Vec3(0, 0, std::max(cc.topDownHeight, 1.0f) / std::sin(Radians(60.0f)));
            pivot = Feet(cc) + Vec3(0, cc.height * 0.5f, 0);
        }
        // Pull the camera in when the boom passes through geometry (sphere of 0.2 m).
        float len = Length(boom);
        float t = 1.0f;
        if (len > 1e-3f) {
            const float kCamRadius = 0.2f;
            World w;
            Vec3 end = pivot + boom;
            AABB region(Min(pivot, end) - Vec3(kCamRadius + 0.1f), Max(pivot, end) + Vec3(kCamRadius + 0.1f));
            GatherWorld(scene, cc.owner, cc.collisionMask, region, w);
            int samples = std::max(2, (int)std::ceil(len / (kCamRadius * 0.5f)));
            Contact c;
            for (int i = 1; i <= samples; ++i) {
                float s = (float)i / (float)samples;
                Vec3 p = pivot + boom * s;
                if (Overlaps(w, p, p, kCamRadius, &c, 1) > 0) {
                    t = std::max(0.0f, (float)(i - 1) / (float)samples);
                    break;
                }
            }
        }
        camPos = pivot + boom * t;
    }
    cam->transform.SetWorldPosition(camPos);
    cam->transform.SetWorldRotation(camRot);
}

} // namespace strata
