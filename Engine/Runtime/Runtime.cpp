// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/Runtime.h"
#include "Assets/AssetManager.h"
#include "Audio/AudioSystem.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Platform/Input.h"
#include "Scripting/GDScript.h"

namespace strata {

Runtime::Runtime() {
    m_scripts.SetPhysics(&m_physics);
    m_physics.SetCallback([this](const CollisionEvent& e) {
        m_scripts.OnCollision(e.a, e.b);
    });
}

bool Runtime::RunScriptFile(const std::string& path, std::string* error) {
    fs::Path resolved = AssetManager::Get().Resolve(path);
    if (!fs::IsFile(resolved)) {
        if (error) *error = "script not found: " + path;
        return false;
    }
    std::string code = fs::ReadText(resolved);
    std::string ext = fs::Extension(resolved);
    if (ext == "gd" || ext == "gds") {
        std::string translateError;
        code = GDScriptToLua(code, &translateError);
        if (!translateError.empty()) {
            if (error) *error = translateError;
            return false;
        }
    }
    return m_scripts.RunString(code, error);
}

void Runtime::Start(Scene& scene) {
    m_scene = &scene;
    m_paused = false;
    m_menu = nullptr;
    m_menuOpen = false;
    for (auto& o : scene.Objects()) {
        if (auto* menu = o->Get<MenuComponent>()) {
            m_menu = menu;
            if (menu->startOpen) m_menuOpen = true;
            break;
        }
    }
    m_physics.Reset();
    for (auto& o : scene.Objects())
        if (auto* rb = o->Get<Rigidbody>()) rb->velocity = {};
    m_scripts.Start(scene);
    if (m_menu && !m_menu->customScriptPath.empty()) {
        std::string menuError;
        if (!RunScriptFile(m_menu->customScriptPath, &menuError))
            STRATA_ERROR("Menu script '{}': {}", m_menu->customScriptPath, menuError);
    }
    auto& audio = AudioSystem::Get();
    for (auto& o : scene.Objects())
        if (auto* a = o->Get<AudioSource>(); a && a->enabled && a->playOnAwake && o->ActiveInHierarchy())
            audio.Play(*a, o->transform.WorldPosition());
}

void Runtime::Stop() {
    if (!m_scene) return;
    AudioSystem::Get().StopAll(*m_scene);
    m_scripts.Stop(m_scene);
    m_menu = nullptr;
    m_menuOpen = false;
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
    if (m_menuOpen) {
        if (Input::IsKeyPressed(Key::Escape)) m_menuOpen = false;
        return;
    }
    if (m_paused && !stepOnce) return;
    float stepDt = stepOnce ? m_scene->settings.fixedTimestep : dt;
    m_weapons.Update(*m_scene, m_physics, stepDt);
    if (stepOnce) m_physics.Step(*m_scene, m_scene->settings.fixedTimestep);
    else m_physics.Update(*m_scene, dt);
    m_scripts.Update(*m_scene, stepOnce ? m_scene->settings.fixedTimestep : dt);
    m_scene->FlushDestroyed();
    SyncAudio();
}

} // namespace strata
