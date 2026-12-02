// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Physics/Physics.h"
#include "Runtime/WeaponSystem.h"
#include "Scene/Scene.h"
#include "Scripting/ScriptSystem.h"
#include <string>
#include <vector>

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
    WeaponSystem& Weapons() { return m_weapons; }
    const WeaponSystem& Weapons() const { return m_weapons; }
    bool MenuOpen() const { return m_menuOpen; }
    void SetMenuOpen(bool open) { m_menuOpen = open; }
    MenuComponent* Menu() { return m_menu; }
    bool RunScriptFile(const std::string& path, std::string* error = nullptr);
    void RequestSceneLoad(const std::string& path) { m_requestedScene = path; }
    bool ConsumeRequestedScene(std::string& path) {
        if (m_requestedScene.empty()) return false;
        path = m_requestedScene;
        m_requestedScene.clear();
        return true;
    }
    // Set by Lua Game.quit(); the host (player or editor) decides how to honour it.
    bool ConsumeQuitRequest() { bool q = m_quitRequested; m_quitRequested = false; return q; }
    void RequestQuit() { m_quitRequested = true; }
    Scene* CurrentScene() const { return m_scene; }

    // Developer cheats (console: sv_cheats, noclip, god, notarget). Off until sv_cheats 1.
    struct Cheats {
        bool enabled = false;
        bool noclip = false;
        bool god = false;
        bool notarget = false;
        float noclipSpeed = 8.0f;
    };
    Cheats& GetCheats() { return m_cheats; }
    void SetNoclip(bool on);

    // Character controller debug view for every controller, not only those with
    // showDebug (console: cl_showcontroller; editor: Debug > Controller Debug (all)).
    bool ControllerDebugAll() const { return m_controllerDebugAll; }
    void SetControllerDebugAll(bool on) { m_controllerDebugAll = on; }

    // Use key: fire "OnUse" on the interactable object under the crosshair.
    bool Use();

private:
    void SyncAudio();
    void ApplyNoclip(float dt);
    void UpdateCharacters(float dt);
    void UpdateEffects(float dt);
    void OnCollision(const CollisionEvent& e);
    void FireEntityTrigger(GameObject* trigger, GameObject* activator);
    void FireEntityOutputs(GameObject* source, const std::string& event, GameObject* activator);
    void ApplyEntityInput(GameObject* target, const std::string& input, const std::string& parameter);
    void UpdatePendingIO(float dt);

    struct PendingIO {
        float delay = 0.0f;
        std::string target;
        std::string input;
        std::string parameter;
    };

    Scene* m_scene = nullptr;
    PhysicsWorld m_physics;
    ScriptSystem m_scripts;
    WeaponSystem m_weapons;
    MenuComponent* m_menu = nullptr;
    bool m_menuOpen = false;
    std::vector<PendingIO> m_pendingIO;
    std::string m_requestedScene;
    bool m_quitRequested = false;
    bool m_paused = false;
    Cheats m_cheats;
    bool m_controllerDebugAll = false;
    bool m_noclipApplied = false;
    bool m_savedGravity = true;
    uint32_t m_savedMask = 0xFFFFFFFFu;
    CharacterMode m_savedMode = CharacterMode::FirstPerson;
};

} // namespace strata
