// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include "Components/Component.h"

namespace strata {

class Scene;
class GameObject;

// Kinematic capsule character controller (collide-and-slide).
//  - Runs in fixed sub-steps of at most kMaxStep seconds, so movement and jump
//    height do not depend on the frame rate.
//  - Displacement is split into chunks no longer than half the capsule radius
//    and resolved against every overlapping collider (boxes, spheres, static
//    triangle meshes, the scene floor plane), so fast motion cannot tunnel.
//  - Contacts whose normal is within maxSlope of +Y are ground; everything
//    else is a wall or ceiling. Walls clip velocity without lifting the
//    character, steps up to stepHeight are climbed, and the capsule snaps down
//    by snapDistance to stay glued to slopes and stair descents.
// Input comes from the keyboard/mouse when readInput is set (Runtime calls
// ReadInput each frame); scripts and tests can write moveInput/jump instead.
class CharacterMotor {
public:
    static constexpr float kMaxStep = 1.0f / 120.0f;
    static constexpr float kMaxFrameDt = 0.1f;   // longer frames are clamped (hitches, breakpoints)

    // Samples WASD/Space/Shift/Ctrl/Q/E and the mouse into the controller.
    static void ReadInput(CharacterController& cc, float dt);
    // Mouse look: applies smoothing toward targetYaw/targetPitch.
    static void UpdateLook(CharacterController& cc, float dt);

    // Simulates one frame for the controller's owner (sub-stepped internally).
    static void Update(Scene& scene, CharacterController& cc, float dt);
    // Places the controller's camera for its mode. Call after Update.
    static void UpdateCamera(Scene& scene, CharacterController& cc);

    // World-space capsule of a controller: segment endpoints (sphere centers) and radius.
    static void Capsule(const CharacterController& cc, Vec3& a, Vec3& b, float& r);
    // Capsule of a controller whose owner sits at `origin`.
    static void CapsuleAt(const CharacterController& cc, const Vec3& origin, Vec3& a, Vec3& b, float& r);
    // Feet position (bottom of the capsule) in world space.
    static Vec3 Feet(const CharacterController& cc);

    // Finds the camera object a controller drives: cameraName, else a child with a Camera.
    static GameObject* FindCamera(Scene& scene, const CharacterController& cc);

    // Teleports the character, clearing velocity and ground state.
    static void Teleport(CharacterController& cc, const Vec3& position);
};

} // namespace strata
