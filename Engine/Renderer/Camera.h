// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"

namespace strata {

struct Camera {
    Vec3 position = {0, 2, 6};
    Quat rotation;
    float fovDeg = 60.0f;
    float nearZ = 0.1f;
    float farZ = 500.0f;
    float aspect = 16.0f / 9.0f;
    bool orthographic = false;
    float orthoSize = 5.0f;

    Mat4 View() const {
        return Mat4::LookAt(position, position + rotation.Forward(), rotation.Up());
    }
    Mat4 Projection() const {
        if (orthographic)
            return Mat4::Ortho(-orthoSize * aspect, orthoSize * aspect, -orthoSize, orthoSize, nearZ, farZ);
        return Mat4::Perspective(Radians(fovDeg), aspect, nearZ, farZ);
    }
    Mat4 ViewProjection() const { return Projection() * View(); }

    // Screen position in [0,1]x[0,1] (origin top-left) -> world ray.
    Ray ScreenRay(float u, float v) const {
        Mat4 inv = ViewProjection().Inverse();
        float nx = u * 2.0f - 1.0f, ny = 1.0f - v * 2.0f;
        Vec3 a = inv.TransformPoint({nx, ny, -1.0f});
        Vec3 b = inv.TransformPoint({nx, ny, 1.0f});
        return Ray(a, b - a);
    }
    // World point -> screen [0,1] (z<0 means behind camera).
    Vec3 WorldToScreen(const Vec3& p) const {
        Vec4 c = ViewProjection() * Vec4(p, 1.0f);
        if (c.w <= 1e-5f) return {-1, -1, -1};
        return {(c.x / c.w) * 0.5f + 0.5f, 0.5f - (c.y / c.w) * 0.5f, c.z / c.w};
    }
};

// Free-fly editor camera: right mouse looks, WASD moves, Q/E (or Space/Ctrl)
// moves vertically. This replaces the old orbit camera as the editor default.
struct FlyCamera {
    Vec3 position = {0, 3, 9};
    float yawDeg = 0.0f;       // turn around Y
    float pitchDeg = -10.0f;   // positive looks up
    float speed = 8.0f;
    float minSpeed = 0.5f;
    float maxSpeed = 80.0f;
    float lookSensitivity = 0.16f;
    float boostMultiplier = 3.5f;
    float slowMultiplier = 0.25f;
    float orthoSize = 8.0f;

    Quat Rotation() const { return Quat::FromEuler({pitchDeg, yawDeg, 0.0f}); }
    Vec3 Forward() const { return Rotation().Forward(); }
    Vec3 Right() const { return Rotation().Right(); }
    Vec3 Up() const { return Rotation().Up(); }

    void Look(float dx, float dy) {
        yawDeg -= dx * lookSensitivity;
        pitchDeg = Clamp(pitchDeg - dy * lookSensitivity, -89.5f, 89.5f);
        if (yawDeg > 360.0f || yawDeg < -360.0f) yawDeg = std::fmod(yawDeg, 360.0f);
    }

    void Move(float forward, float right, float up, float dt, bool planar = false) {
        Vec3 f = planar ? Vec3(-std::sin(Radians(yawDeg)), 0, -std::cos(Radians(yawDeg))) : Forward();
        Vec3 r = planar ? Vec3(std::cos(Radians(yawDeg)), 0, -std::sin(Radians(yawDeg))) : Right();
        Vec3 u = planar ? Vec3(0, 1, 0) : Up();
        Vec3 d = f * forward + r * right + u * up;
        if (LengthSq(d) > 1e-6f) position += Normalize(d) * (speed * dt);
    }

    void Zoom(float amount, bool orthographic) {
        if (orthographic) orthoSize = Clamp(orthoSize * std::pow(0.9f, amount), 0.25f, 400.0f);
        else speed = Clamp(speed * std::pow(1.12f, amount), minSpeed, maxSpeed);
    }

    void Focus(const Vec3& target, float distance = 8.0f) {
        Vec3 d = Normalize(target - position);
        if (LengthSq(d) <= 1e-6f) d = Forward();
        pitchDeg = Degrees(std::asin(Clamp(d.y, -1.0f, 1.0f)));
        yawDeg = Degrees(std::atan2(-d.x, -d.z));
        position = target - Rotation().Forward() * std::max(distance, 0.25f);
    }

    void SetView(int view) {
        if (view == 1) { pitchDeg = -89.5f; yawDeg = 0.0f; }
        else if (view == 2) { pitchDeg = 0.0f; yawDeg = 0.0f; }
        else if (view == 3) { pitchDeg = 0.0f; yawDeg = 90.0f; }
        else { pitchDeg = -10.0f; yawDeg = 0.0f; }
    }

    void Apply(Camera& cam) const {
        cam.position = position;
        cam.rotation = Rotation();
    }
};

// Orbit camera retained for optional tools and compatibility.
struct OrbitController {
    Vec3 target = {0, 1, 0};
    float distance = 10.0f;
    float yawDeg = -35.0f;   // rotation about Y
    float pitchDeg = 25.0f;  // above horizon

    void Orbit(float dx, float dy) {
        yawDeg -= dx * 0.3f;
        pitchDeg = Clamp(pitchDeg + dy * 0.3f, -89.0f, 89.0f);
    }
    void Zoom(float amount) { distance = Clamp(distance * std::pow(0.9f, amount), 0.2f, 400.0f); }
    void Pan(const Camera& cam, float dx, float dy) {
        float s = distance * 0.0015f;
        target += cam.rotation.Right() * (-dx * s) + cam.rotation.Up() * (dy * s);
    }
    void Apply(Camera& cam) const {
        float yaw = Radians(yawDeg), pit = Radians(pitchDeg);
        Vec3 dir(std::cos(pit) * std::sin(yaw), std::sin(pit), std::cos(pit) * std::cos(yaw));
        cam.position = target + dir * distance;
        // Look at target: build rotation from yaw/pitch (forward = -dir).
        cam.rotation = Quat::FromEuler({-pitchDeg, yawDeg, 0.0f});
    }
};

} // namespace strata
