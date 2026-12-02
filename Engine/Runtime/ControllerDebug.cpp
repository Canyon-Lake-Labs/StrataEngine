// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/ControllerDebug.h"
#include "Physics/CharacterMotor.h"
#include "Renderer/SceneRenderer.h"
#include "Scene/Scene.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

namespace strata::ControllerDebug {

namespace {

constexpr float kVelocityScale = 0.25f;   // velocity arrow: metres drawn per m/s

const Vec3 kGrounded(0.3f, 1.0f, 0.4f);
const Vec3 kAirborne(1.0f, 0.85f, 0.2f);
const Vec3 kProbe(0.2f, 0.9f, 1.0f);
const Vec3 kProbeMiss(0.5f, 0.5f, 0.55f);
const Vec3 kContact(1.0f, 0.25f, 0.25f);
const Vec3 kContactNormal(1.0f, 0.4f, 0.9f);
const Vec3 kGroundNormal(0.35f, 0.6f, 1.0f);
const Vec3 kWish(1.0f, 1.0f, 1.0f);
const Vec3 kVelocity(1.0f, 0.55f, 0.1f);

// Controllers the debug view covers, in scene order.
template <typename Fn>
void ForEachShown(const Scene& scene, bool all, Fn&& fn) {
    for (auto& up : scene.Objects()) {
        const GameObject* o = up.get();
        auto* cc = o->Get<CharacterController>();
        if (!cc || !cc->enabled || o->pendingDestroy || !o->ActiveInHierarchy()) continue;
        if (all || cc->showDebug) fn(*o, *cc);
    }
}

void Basis(const Vec3& axis, Vec3& u, Vec3& v) {
    Vec3 ref = std::fabs(axis.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
    u = Normalize(Cross(axis, ref));
    v = Cross(axis, u);
}

void Arrow(SceneRenderer& r, const Vec3& from, const Vec3& to, const Vec3& color) {
    Vec3 d = to - from;
    float len = Length(d);
    if (len < 1e-3f) return;
    r.AddLine(from, to, color);
    Vec3 dir = d / len, u, v;
    Basis(dir, u, v);
    float head = std::min(0.12f, len * 0.3f);
    Vec3 back = to - dir * head;
    r.AddLine(to, back + u * head * 0.5f, color);
    r.AddLine(to, back - u * head * 0.5f, color);
    r.AddLine(to, back + v * head * 0.5f, color);
    r.AddLine(to, back - v * head * 0.5f, color);
}

void Capsule(SceneRenderer& r, const Vec3& a, const Vec3& b, float radius, const Vec3& color) {
    Vec3 axis = b - a;
    axis = LengthSq(axis) > 1e-8f ? Normalize(axis) : Vec3(0, 1, 0);
    Vec3 u, v;
    Basis(axis, u, v);
    constexpr int kSeg = 20;
    constexpr float kTau = 6.2831853f;
    // Rings at both sphere centers, and side lines between them.
    for (int i = 0; i < kSeg; ++i) {
        float t0 = kTau * i / kSeg, t1 = kTau * (i + 1) / kSeg;
        Vec3 p0 = (u * std::cos(t0) + v * std::sin(t0)) * radius;
        Vec3 p1 = (u * std::cos(t1) + v * std::sin(t1)) * radius;
        r.AddLine(a + p0, a + p1, color);
        r.AddLine(b + p0, b + p1, color);
    }
    for (const Vec3& side : {u, -u, v, -v}) r.AddLine(a + side * radius, b + side * radius, color);
    // Half arcs over each cap, in two planes through the axis.
    for (const Vec3& side : {u, v}) {
        for (int i = 0; i < kSeg / 2; ++i) {
            float t0 = 3.14159265f * i / (kSeg / 2), t1 = 3.14159265f * (i + 1) / (kSeg / 2);
            Vec3 q0 = side * std::cos(t0), q1 = side * std::cos(t1);
            r.AddLine(b + (q0 + axis * std::sin(t0)) * radius, b + (q1 + axis * std::sin(t1)) * radius, color);
            r.AddLine(a + (q0 - axis * std::sin(t0)) * radius, a + (q1 - axis * std::sin(t1)) * radius, color);
        }
    }
}

void Cross3(SceneRenderer& r, const Vec3& p, float s, const Vec3& color) {
    r.AddLine(p - Vec3(s, 0, 0), p + Vec3(s, 0, 0), color);
    r.AddLine(p - Vec3(0, s, 0), p + Vec3(0, s, 0), color);
    r.AddLine(p - Vec3(0, 0, s), p + Vec3(0, 0, s), color);
}

} // namespace

void QueueLines(const Scene& scene, SceneRenderer& renderer, bool all) {
    ForEachShown(scene, all, [&](const GameObject&, const CharacterController& cc) {
        Vec3 a, b;
        float radius;
        CharacterMotor::Capsule(cc, a, b, radius);
        Capsule(renderer, a, b, radius, cc.grounded ? kGrounded : kAirborne);

        // Ground probe: the downward sweep the motor made last step.
        renderer.AddLine(cc.probeStart, cc.probeEnd, cc.grounded ? kProbe : kProbeMiss);
        Cross3(renderer, cc.probeEnd, 0.04f, cc.grounded ? kProbe : kProbeMiss);

        for (int i = 0; i < std::min(cc.contactCount, CharacterController::kMaxContacts); ++i) {
            Cross3(renderer, cc.contactPoints[i], 0.05f, kContact);
            Arrow(renderer, cc.contactPoints[i], cc.contactPoints[i] + cc.contactNormals[i] * 0.3f, kContactNormal);
        }

        Vec3 feet = CharacterMotor::Feet(cc);
        if (cc.grounded) Arrow(renderer, feet, feet + cc.groundNormal * 0.6f, kGroundNormal);
        Vec3 lift(0, 0.05f, 0);
        if (LengthSq(cc.inputDir) > 1e-6f) Arrow(renderer, feet + lift, feet + lift + cc.inputDir, kWish);
        Vec3 mid = (a + b) * 0.5f;
        if (LengthSq(cc.velocity) > 1e-4f) Arrow(renderer, mid, mid + cc.velocity * kVelocityScale, kVelocity);
    });
}

void DrawReadout(const Scene& scene, ImDrawList* dl, float x, float y, float frameDt, bool all) {
    if (!dl) return;
    std::vector<std::pair<std::string, ImU32>> lines;
    const ImU32 head = IM_COL32(255, 200, 90, 255), text = IM_COL32(235, 235, 235, 255), dim = IM_COL32(160, 160, 170, 255);
    ForEachShown(scene, all, [&](const GameObject& o, const CharacterController& cc) {
        if (!lines.empty()) lines.push_back({"", text});
        Vec3 v = cc.velocity;
        float horiz = std::sqrt(v.x * v.x + v.z * v.z);
        lines.push_back({std::format("{}  [{}]", o.name, CharacterModeName(cc.mode)), head});
        lines.push_back({std::format("velocity   {:5.2f} m/s  horiz {:5.2f}  vert {:+5.2f}", Length(v), horiz, v.y), text});
        lines.push_back({std::format("measured   {:5.2f} m/s", Length(cc.actualVelocity)), dim});
        if (cc.grounded)
            lines.push_back({std::format("grounded   yes  on {}", cc.groundObject ? cc.groundObject->name : std::string("floor")), text});
        else
            lines.push_back({std::format("grounded   no   ({:.2f} s in air)", cc.timeSinceGrounded), text});
        lines.push_back({std::format("ground n   ({:+.2f} {:+.2f} {:+.2f})  slope {:.1f} deg",
                                     cc.groundNormal.x, cc.groundNormal.y, cc.groundNormal.z, cc.slopeAngle), text});
        lines.push_back({std::format("collision  wall {}  ceiling {}  step {}  snap {}  contacts {}",
                                     cc.hitWall ? 1 : 0, cc.hitCeiling ? 1 : 0, cc.steppedUp ? 1 : 0,
                                     cc.snapped ? 1 : 0, cc.contactCount), text});
        std::string held;
        if (cc.sprintInput) held += " sprint";
        if (cc.crouchInput) held += " crouch";
        if (cc.jumpHeld) held += " jump";
        if (cc.jumping) held += " (jumping)";
        lines.push_back({std::format("input      move ({:+.2f} {:+.2f})  dir ({:+.2f} {:+.2f} {:+.2f}){}",
                                     cc.moveInput.x, cc.moveInput.y, cc.inputDir.x, cc.inputDir.y, cc.inputDir.z, held), text});
        lines.push_back({std::format("look       yaw {:.1f}  pitch {:.1f}", cc.yaw, cc.pitch), text});
        lines.push_back({std::format("frame      {:.2f} ms ({:.0f} fps)  physics {:.2f} ms x {}",
                                     frameDt * 1000.0f, frameDt > 0 ? 1.0f / frameDt : 0.0f,
                                     cc.lastStepDt * 1000.0f, cc.lastSubsteps), text});
    });
    if (lines.empty()) return;
    lines.push_back({"capsule green=ground yellow=air  cyan probe  red contacts", dim});
    lines.push_back({"blue ground normal  white input  orange velocity (x0.25)", dim});

    float lineH = ImGui::GetTextLineHeight(), w = 0;
    for (auto& l : lines) w = std::max(w, ImGui::CalcTextSize(l.first.c_str()).x);
    const float pad = 6.0f;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w + pad * 2, y + lineH * lines.size() + pad * 2), IM_COL32(10, 12, 16, 190), 4.0f);
    float ty = y + pad;
    for (auto& l : lines) {
        dl->AddText(ImVec2(x + pad, ty), l.second, l.first.c_str());
        ty += lineH;
    }
}

} // namespace strata::ControllerDebug
