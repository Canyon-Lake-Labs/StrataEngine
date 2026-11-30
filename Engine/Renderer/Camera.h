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

// Orbit camera used by the editor viewport.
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
