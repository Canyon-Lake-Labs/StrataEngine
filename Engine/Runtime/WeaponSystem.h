// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Components/Component.h"
#include "Renderer/Camera.h"
#include <vector>

namespace strata {

class Scene;
class PhysicsWorld;
class Mesh;
struct Material;

struct WeaponBeam {
    Vec3 a;
    Vec3 b;
    Vec3 color;
    float life = 0.05f;
};

// Runtime-side Source-style weapon behavior. The component is the data; this
// class is the "CBaseCombatWeapon" equivalent that reads input and drives
// hitscan/projectile/physics-gun behavior.
class WeaponSystem {
public:
    void Update(Scene& scene, PhysicsWorld& physics, float dt);
    void SetEnabled(bool on) { m_enabled = on; m_beams.clear(); }
    bool Enabled() const { return m_enabled; }
    void SetActiveSlot(int slot) { m_activeSlot = slot < 1 ? 1 : slot; }
    int ActiveSlot() const { return m_activeSlot; }

    WeaponComponent* Active(Scene& scene) const;
    GameObject* ActiveObject(Scene& scene) const;

    bool BuildViewModel(Scene& scene, const Camera& cam, Mesh*& mesh, Mat4& model, Material& material, float& fov);
    const std::vector<WeaponBeam>& Beams() const { return m_beams; }

private:
    WeaponComponent* FindOnPlayer(Scene& scene, int slot) const;
    void StartFireAnimation(WeaponComponent& w);
    void AdvanceAnimation(WeaponComponent& w, float dt);
    void Fire(Scene& scene, PhysicsWorld& physics, GameObject* obj, WeaponComponent& w, const Camera& cam);
    void UpdatePhysicsGun(Scene& scene, PhysicsWorld& physics, GameObject* obj, WeaponComponent& w, const Camera& cam, float dt);
    Camera PlayerCamera(Scene& scene) const;

    std::vector<WeaponBeam> m_beams;
    bool m_enabled = true;
    int m_activeSlot = 1;
    int m_animSlot = -1;
    int m_animStage = -1;
    float m_animTime = 0.0f;
    bool m_animPlaying = false;
    bool m_animReturning = false;
    bool m_animPrebuilt = false;
};

} // namespace strata
