// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <functional>
#include <string>

struct lua_State;

namespace strata {

class Scene;
class GameObject;
class PhysicsWorld;

// Lua 5.4 scripting. Each ScriptComponent gets its own environment table, so
// scripts may define globals `init(self)`, `update(self, dt)` and
// `onCollision(self, other)` without clashing. A script that raises an error is
// disabled (component.failed) and the message is reported through the sink.
class ScriptSystem {
public:
    using Sink = std::function<void(const std::string&, bool isError)>;

    ScriptSystem();
    ~ScriptSystem();
    ScriptSystem(const ScriptSystem&) = delete;
    ScriptSystem& operator=(const ScriptSystem&) = delete;

    void SetSink(Sink s) { m_sink = std::move(s); }
    void SetPhysics(PhysicsWorld* p) { m_physics = p; }

    // Loads and runs init() for every active object with a script.
    void Start(Scene& scene);
    void Update(Scene& scene, float dt);
    void OnCollision(GameObject* a, GameObject* b);
    void Stop(Scene* scene);   // releases environments and resets the Lua state

    // Runs a snippet in the global environment (console `lua` command / tests).
    bool RunString(const std::string& code, std::string* error = nullptr);

    int ErrorCount() const { return m_errors; }
    Scene* CurrentScene() const { return m_scene; }
    PhysicsWorld* Physics() const { return m_physics; }
    void Report(const std::string& msg, bool isError);

private:
    void Reset();
    bool LoadScript(GameObject& obj);
    void CallHook(GameObject& obj, const char* fn, int extraArgs, GameObject* other, float dt);

    lua_State* L = nullptr;
    Scene* m_scene = nullptr;
    PhysicsWorld* m_physics = nullptr;
    Sink m_sink;
    int m_errors = 0;
};

} // namespace strata
