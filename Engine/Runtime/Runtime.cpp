// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/Runtime.h"
#include "Audio/AudioSystem.h"

namespace strata {

Runtime::Runtime() {
    m_scripts.SetPhysics(&m_physics);
    m_physics.SetCallback([this](const CollisionEvent& e) {
        m_scripts.OnCollision(e.a, e.b);
    });
}

void Runtime::Start(Scene& scene) {
    m_scene = &scene;
    m_paused = false;
    m_physics.Reset();
    for (auto& o : scene.Objects())
        if (auto* rb = o->Get<Rigidbody>()) rb->velocity = {};
    m_scripts.Start(scene);
    auto& audio = AudioSystem::Get();
    for (auto& o : scene.Objects())
        if (auto* a = o->Get<AudioSource>(); a && a->enabled && a->playOnAwake && o->ActiveInHierarchy())
            audio.Play(*a, o->transform.WorldPosition());
}

void Runtime::Stop() {
    if (!m_scene) return;
    AudioSystem::Get().StopAll(*m_scene);
    m_scripts.Stop(m_scene);
    m_scene = nullptr;
}

void Runtime::SyncAudio() {
    auto& audio = AudioSystem::Get();
    if (!audio.Available()) return;
    if (GameObject* cam = m_scene->FindPrimaryCamera()) {
        Quat q = cam->transform.WorldRotation();
        audio.SetListener(cam->transform.WorldPosition(), q.Forward(), q * Vec3(0, 1, 0));
    }
    for (auto& o : m_scene->Objects())
        if (auto* a = o->Get<AudioSource>(); a && a->runtimeSource)
            audio.UpdateSource(*a, o->transform.WorldPosition());
}

void Runtime::Update(float dt, bool stepOnce) {
    if (!m_scene) return;
    if (m_paused && !stepOnce) return;
    if (stepOnce) m_physics.Step(*m_scene, m_scene->settings.fixedTimestep);
    else m_physics.Update(*m_scene, dt);
    m_scripts.Update(*m_scene, stepOnce ? m_scene->settings.fixedTimestep : dt);
    m_scene->FlushDestroyed();
    SyncAudio();
}

} // namespace strata
