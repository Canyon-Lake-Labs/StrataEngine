// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Physics/Physics.h"
#include "Scene/Scene.h"
#include "Scripting/ScriptSystem.h"
#include <string>

namespace strata {

// Ties physics, scripts and audio to a Scene. Used by editor Play mode and the
// standalone player. The editor snapshots the scene before Start() and
// restores it after Stop(); the runtime itself never touches that snapshot.
class Runtime {
public:
    Runtime();

    void Start(Scene& scene);
    void Stop();
    void SetPaused(bool p) { m_paused = p; }
    bool Paused() const { return m_paused; }
    bool Running() const { return m_scene != nullptr; }

    // Advances one frame. Does nothing while paused unless stepOnce is set.
    void Update(float dt, bool stepOnce = false);

    PhysicsWorld& Physics() { return m_physics; }
    ScriptSystem& Scripts() { return m_scripts; }
    Scene* CurrentScene() const { return m_scene; }

private:
    void SyncAudio();

    Scene* m_scene = nullptr;
    PhysicsWorld m_physics;
    ScriptSystem m_scripts;
    bool m_paused = false;
};

} // namespace strata
