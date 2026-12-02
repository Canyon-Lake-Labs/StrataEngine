// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/WeaponSystem.h"
#include "Assets/AssetManager.h"
#include "Platform/Input.h"
#include "Physics/Physics.h"
#include "Renderer/Mesh.h"
#include "Renderer/Material.h"
#include "Scene/Scene.h"
#include <algorithm>
#include <cmath>

namespace strata {

namespace {
float Rand01() { return (float)std::rand() / (float)RAND_MAX; }

// The body carrying the weapon (nearest ancestor-or-self with a character controller,
// else with a rigidbody). Weapon rays skip it so a camera inside the player's own
// collider does not shoot the player.
const GameObject* ShooterBody(const GameObject* o) {
    for (const GameObject* p = o; p; p = p->transform.parent)
        if (p->Get<CharacterController>()) return p;
    for (const GameObject* p = o; p; p = p->transform.parent)
        if (p->Get<Rigidbody>()) return p;
    return nullptr;
}
}

Camera WeaponSystem::PlayerCamera(Scene& scene) const {
    Camera cam;
    if (GameObject* o = scene.FindPrimaryCamera()) {
        cam.position = o->transform.WorldPosition();
        cam.rotation = o->transform.WorldRotation();
        if (auto* cc = o->Get<CameraComponent>()) {
            cam.fovDeg = cc->fovDeg;
            cam.nearZ = cc->nearZ;
            cam.farZ = cc->farZ;
            cam.orthographic = cc->orthographic;
            cam.orthoSize = cc->orthoSize;
        }
    }
    return cam;
}

WeaponComponent* WeaponSystem::FindOnPlayer(Scene& scene, int slot) const {
    GameObject* cam = scene.FindPrimaryCamera();
    for (GameObject* o = cam; o; o = o->transform.parent) {
        for (auto& c : o->components) {
            if (auto* w = dynamic_cast<WeaponComponent*>(c.get())) {
                if (slot < 0 || w->slot == slot) return w;
            }
        }
    }
    return nullptr;
}

GameObject* WeaponSystem::ActiveObject(Scene& scene) const {
    if (!m_enabled) return nullptr;
    WeaponComponent* w = FindOnPlayer(scene, m_activeSlot);
    if (!w) w = FindOnPlayer(scene, -1);
    return w ? w->owner : nullptr;
}

WeaponComponent* WeaponSystem::Active(Scene& scene) const {
    if (!m_enabled) return nullptr;
    WeaponComponent* w = FindOnPlayer(scene, m_activeSlot);
    if (!w) w = FindOnPlayer(scene, -1);
    return w;
}

bool WeaponSystem::BuildViewModel(Scene& scene, const Camera& cam, Mesh*& mesh, Mat4& model, Material& material, float& fov) {
    if (!m_enabled) return false;
    WeaponComponent* w = FindOnPlayer(scene, m_activeSlot);
    if (!w) w = FindOnPlayer(scene, -1);
    if (!w || !w->enabled) return false;
    mesh = AssetManager::Get().GetMesh(w->viewModelPath.empty() ? "builtin:viewmodel_rifle" : w->viewModelPath);
    if (!mesh) return false;
    fov = w->viewModelFov;
    Vec3 offset = w->viewModelOffset;
    Vec3 rotation = w->viewModelRotation;
    Vec3 scale = w->viewModelScale;
    if (m_animPlaying) {
        if (m_animPrebuilt) {
            float duration = std::max(0.01f, w->prebuiltDuration);
            float t = Clamp(m_animTime / duration, 0.0f, 1.0f);
            if (m_animReturning) t = 1.0f - t;
            offset += cam.rotation.Up() * (-w->prebuiltRaise * (1.0f - t));
        } else if (!w->fireStages.empty()) {
            auto stageOffset = [&](int index) {
                if (index < 0) return w->viewModelOffset;
                return w->viewModelOffset + w->fireStages[(size_t)index].offset;
            };
            auto stageRotation = [&](int index) {
                if (index < 0) return w->viewModelRotation;
                return w->viewModelRotation + w->fireStages[(size_t)index].rotation;
            };
            auto stageScale = [&](int index) {
                if (index < 0) return w->viewModelScale;
                return w->viewModelScale * w->fireStages[(size_t)index].scale;
            };
            if (m_animReturning) {
                int last = (int)w->fireStages.size() - 1;
                float t = Clamp(m_animTime / std::max(0.01f, w->returnDuration), 0.0f, 1.0f);
                float e = t * t * (3.0f - 2.0f * t);
                offset = Lerp(stageOffset(last), w->viewModelOffset, e);
                rotation = Lerp(stageRotation(last), w->viewModelRotation, e);
                scale = Lerp(stageScale(last), w->viewModelScale, e);
            } else {
                int index = Clamp(m_animStage, 0, (int)w->fireStages.size() - 1);
                const auto& st = w->fireStages[(size_t)index];
                float t = Clamp(m_animTime / std::max(0.01f, st.duration), 0.0f, 1.0f);
                float e = t * t * (3.0f - 2.0f * t);
                offset = Lerp(stageOffset(index - 1), stageOffset(index), e);
                rotation = Lerp(stageRotation(index - 1), stageRotation(index), e);
                scale = Lerp(stageScale(index - 1), stageScale(index), e);
            }
        }
    }
    Vec3 pos = cam.position + cam.rotation.Right() * offset.x +
               cam.rotation.Up() * (offset.y - w->runtimeKick * 0.35f) +
               cam.rotation.Forward() * (offset.z - w->runtimeKick);
    Quat rot = cam.rotation * Quat::FromEuler(rotation);
    model = Mat4::TRS(pos, rot, scale);
    material = {};
    material.metallic = 0.72f;
    material.roughness = 0.32f;
    material.albedo = w->kind == WeaponKind::PhysicsGun ? Vec3(0.16f, 0.45f, 0.62f) : Vec3(0.19f, 0.21f, 0.24f);
    material.emissive = w->kind == WeaponKind::PhysicsGun ? Vec3(0.015f, 0.08f, 0.12f) : Vec3(0.01f, 0.01f, 0.012f);
    if (w->viewModelPath == "builtin:viewmodel_shotgun") {   // warm gunmetal for the shotgun
        material.albedo = {0.34f, 0.25f, 0.17f};
        material.metallic = 0.45f;
        material.roughness = 0.5f;
        material.emissive = {0.012f, 0.008f, 0.004f};
    }
    return true;
}

void WeaponSystem::StartFireAnimation(WeaponComponent& w) {
    m_animSlot = m_activeSlot;
    m_animStage = 0;
    m_animTime = 0.0f;
    m_animPlaying = true;
    m_animReturning = false;
    m_animPrebuilt = w.usePrebuiltFire || w.fireStages.empty();
}

void WeaponSystem::AdvanceAnimation(WeaponComponent& w, float dt) {
    if (!m_animPlaying) return;
    if (m_animPrebuilt) {
        float duration = std::max(0.01f, w.prebuiltDuration);
        m_animTime += dt * (m_animReturning ? w.returnSpeed : w.animationSpeed);
        if (m_animTime >= duration) {
            if (m_animReturning) {
                m_animTime = 0.0f;
                m_animPlaying = false;
            } else if (w.returnToNormal) {
                m_animTime = 0.0f;
                m_animReturning = true;
            } else {
                m_animPlaying = false;
            }
        }
        return;
    }

    if (w.fireStages.empty()) { m_animPlaying = false; return; }
    if (m_animReturning) {
        m_animTime += dt * w.returnSpeed;
        if (m_animTime >= std::max(0.01f, w.returnDuration)) {
            m_animTime = 0.0f;
            m_animReturning = false;
            m_animPlaying = false;
        }
        return;
    }

    m_animStage = Clamp(m_animStage, 0, (int)w.fireStages.size() - 1);
    const ViewmodelStage& st = w.fireStages[(size_t)m_animStage];
    m_animTime += dt * w.animationSpeed;
    float doneAt = std::max(0.01f, st.duration) * Clamp(st.nearT, 0.01f, 1.0f);
    if (m_animTime >= doneAt) {
        m_animTime = 0.0f;
        if (m_animStage + 1 < (int)w.fireStages.size()) {
            ++m_animStage;
        } else if (w.returnToNormal) {
            m_animReturning = true;
        } else {
            m_animPlaying = false;
        }
    }
}

void WeaponSystem::Update(Scene& scene, PhysicsWorld& physics, float dt) {
    if (!m_enabled) return;
    for (int i = 0; i < 9; ++i)
        if (Input::IsKeyPressed((Key)((int)Key::Num1 + i))) m_activeSlot = i + 1;
    for (auto& b : m_beams) b.life -= dt;
    m_beams.erase(std::remove_if(m_beams.begin(), m_beams.end(), [](const WeaponBeam& b) { return b.life <= 0.0f; }), m_beams.end());

    WeaponComponent* w = FindOnPlayer(scene, m_activeSlot);
    if (!w) w = FindOnPlayer(scene, -1);
    if (!w || !w->enabled) return;
    GameObject* obj = w->owner;
    if (!obj) return;
    if (m_animSlot != m_activeSlot) {
        m_animPlaying = false;
        m_animReturning = false;
        m_animTime = 0.0f;
        m_animSlot = m_activeSlot;
    }

    AdvanceAnimation(*w, dt);
    w->cooldown = std::max(0.0f, w->cooldown - dt);
    w->runtimeKick = std::max(0.0f, w->runtimeKick - dt * 5.0f);
    if (w->reloading) {
        w->reloadTimer -= dt;
        if (w->reloadTimer <= 0.0f) {
            w->reloading = false;
            int need = std::max(0, w->clipSize - w->ammoInClip);
            int take = w->infiniteAmmo ? need : std::min(need, w->reserveAmmo);
            w->ammoInClip += take;
            if (!w->infiniteAmmo) w->reserveAmmo -= take;
        }
    }
    if (w->ammoInClip < 0) w->ammoInClip = w->defaultClip;

    Camera cam = PlayerCamera(scene);

    if (w->kind == WeaponKind::PhysicsGun) {
        UpdatePhysicsGun(scene, physics, obj, *w, cam, dt);
        return;
    }

    if (Input::IsKeyPressed(Key::R)) {
        if (!w->reloading && w->ammoInClip < w->clipSize && (w->infiniteAmmo || w->reserveAmmo > 0)) {
            w->reloading = true;
            w->reloadTimer = w->reloadTime;
        }
    }

    bool wants = w->automatic ? Input::IsMouseDown(MouseButton::Left) : Input::IsMousePressed(MouseButton::Left);
    if (!wants || w->reloading || w->cooldown > 0.0f) return;
    if (!w->infiniteAmmo && w->ammoInClip <= 0) {
        if (w->reserveAmmo > 0) {
            w->reloading = true;
            w->reloadTimer = w->reloadTime;
        }
        return;
    }

    w->cooldown = std::max(0.02f, w->cycleTime);
    w->runtimeKick = std::min(0.12f, w->runtimeKick + w->viewKick);
    if (!w->infiniteAmmo) --w->ammoInClip;
    StartFireAnimation(*w);
    Fire(scene, physics, obj, *w, cam);
}

void WeaponSystem::Fire(Scene& scene, PhysicsWorld& physics, GameObject* obj, WeaponComponent& w, const Camera& cam) {
    Vec3 forward = cam.rotation.Forward();
    Vec3 muzzle = cam.position + cam.rotation.Right() * (w.viewModelOffset.x * 0.55f) +
                  cam.rotation.Up() * (w.viewModelOffset.y * 0.55f) +
                  cam.rotation.Forward() * 0.55f;

    if (w.kind == WeaponKind::Projectile) {
        auto* p = scene.CreatePrimitive("sphere", scene.UniqueName("Projectile"));
        p->transform.position = muzzle;
        p->transform.scale = Vec3(std::max(0.02f, w.projectileRadius * 2.0f));
        if (auto* sc = p->Get<SphereCollider>()) sc->radius = std::max(0.02f, w.projectileRadius);
        if (auto* rb = p->Add<Rigidbody>()) {
            rb->mass = 0.12f;
            rb->useGravity = w.projectileGravity > 0.0f;
            rb->drag = 0.0f;
            rb->velocity = forward * w.projectileSpeed;
        }
        if (auto* mr = p->Get<MeshRenderer>()) {
            mr->material.albedo = w.beamColor;
            mr->material.emissive = w.beamColor * 2.2f;
            mr->material.metallic = 0.0f;
            mr->material.roughness = 0.25f;
        }
        m_beams.push_back({muzzle, muzzle + forward * 2.0f, w.beamColor, 0.08f});
        return;
    }

    for (int pellet = 0; pellet < std::max(1, w.pellets); ++pellet) {
        Vec3 dir = forward;
        if (w.spreadDeg > 0.0001f) {
            float sx = (Rand01() * 2.0f - 1.0f) * w.spreadDeg;
            float sy = (Rand01() * 2.0f - 1.0f) * w.spreadDeg;
            Quat q = Quat::FromAxisAngle(cam.rotation.Up(), Radians(sx)) *
                     Quat::FromAxisAngle(cam.rotation.Right(), Radians(sy));
            dir = Normalize(q * forward);
        }
        Ray ray(cam.position, dir);
        RaycastHit hit;
        Vec3 end = ray.At(w.range);
        if (physics.Raycast(scene, ray, w.range, hit, ShooterBody(obj)) && hit.object) {
            end = hit.point;
            if (auto* rb = hit.object->Get<Rigidbody>(); rb && !rb->isStatic) {
                float invMass = 1.0f / std::max(0.05f, rb->mass);
                rb->velocity += dir * (w.impulse * invMass);
                Vec3 lever = hit.point - hit.object->transform.WorldPosition();
                rb->angularVelocity += Clamp(Cross(lever, dir) * (w.impulse * 4.0f * invMass), -540.0f, 540.0f);
            }
            if (auto* mr = hit.object->Get<MeshRenderer>()) {
                mr->material.emissive += w.beamColor * 0.04f;
            }
        }
        m_beams.push_back({muzzle, end, w.impulse > 0.0f ? w.beamColor : Vec3(0.8f, 0.85f, 1.0f), 0.045f});
    }
}

void WeaponSystem::UpdatePhysicsGun(Scene& scene, PhysicsWorld& physics, GameObject* obj, WeaponComponent& w, const Camera& cam, float dt) {
    Vec3 forward = cam.rotation.Forward();
    Vec3 muzzle = cam.position + cam.rotation.Right() * (w.viewModelOffset.x * 0.55f) +
                  cam.rotation.Up() * (w.viewModelOffset.y * 0.55f) +
                  cam.rotation.Forward() * 0.55f;

    GameObject* held = w.grabbed ? scene.FindById(w.grabbed) : nullptr;
    if (w.grabbing && (!held || !held->Get<Rigidbody>())) {
        w.grabbing = false;
        w.grabbed = UUID();
        held = nullptr;
    }

    if (Input::IsMousePressed(MouseButton::Left) && !w.grabbing) {
        Ray ray(cam.position, forward);
        RaycastHit hit;
        if (physics.Raycast(scene, ray, w.grabDistance, hit, ShooterBody(obj)) && hit.object) {
            if (auto* rb = hit.object->Get<Rigidbody>(); rb && !rb->isStatic) {
                w.grabbed = hit.object->id;
                w.grabbing = true;
                held = hit.object;
            }
        }
    }

    if (w.grabbing && held) {
        auto* rb = held->Get<Rigidbody>();
        if (rb) {
            Vec3 target = cam.position + forward * w.grabDistance;
            Vec3 delta = target - held->transform.WorldPosition();
            float invMass = 1.0f / std::max(0.05f, rb->mass);
            rb->velocity += delta * (w.grabForce * invMass * dt);
            rb->velocity *= std::max(0.0f, 1.0f - w.grabDamping * dt);
            // Tilt the held body with mouse movement: left/right yaw and up/down pitch.
            Vec2 md = Input::MouseDelta();
            rb->angularVelocity += cam.rotation.Up() * (md.x * w.grabTorque * dt * 0.08f);
            rb->angularVelocity += cam.rotation.Right() * (md.y * w.grabTorque * dt * 0.08f);
            rb->angularVelocity = Clamp(rb->angularVelocity, -720.0f, 720.0f);
            m_beams.push_back({muzzle, held->transform.WorldPosition(), w.beamColor, 0.03f});
        }
    }

    if (Input::IsMouseReleased(MouseButton::Left)) {
        w.grabbing = false;
        w.grabbed = UUID();
        held = nullptr;
    }

    if (Input::IsMousePressed(MouseButton::Right)) {
        if (w.grabbing && held) {
            if (auto* rb = held->Get<Rigidbody>()) rb->velocity += forward * (w.throwImpulse / std::max(0.05f, rb->mass));
            w.grabbing = false;
            w.grabbed = UUID();
            m_beams.push_back({muzzle, muzzle + forward * 2.0f, w.beamColor, 0.08f});
        } else {
            Ray ray(cam.position, forward);
            RaycastHit hit;
            if (physics.Raycast(scene, ray, w.grabDistance, hit, ShooterBody(obj)) && hit.object) {
                if (auto* rb = hit.object->Get<Rigidbody>(); rb && !rb->isStatic)
                    rb->velocity += forward * (w.throwImpulse / std::max(0.05f, rb->mass));
                m_beams.push_back({muzzle, hit.point, w.beamColor, 0.08f});
            }
        }
    }
}

} // namespace strata
